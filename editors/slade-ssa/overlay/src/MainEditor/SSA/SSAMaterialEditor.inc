namespace
{
struct MaterialState
{
    vector<uint8_t> prefix;string image;bool masked=false;
    bool read(const MemChunk& data)
    {
        if(data.size()<52 || data.size()>65536 || memcmp(data.data(),"SSAMED02",8))return false;
        size_t at=40;bool ok=true;
        auto word=[&](){if(at+4>data.size()){ok=false;return uint32_t(0);}auto* p=data.data()+at;at+=4;return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        auto text=[&](){auto n=word();if(!ok || n>1024 || at+n>data.size()){ok=false;return string{};}string value(reinterpret_cast<const char*>(data.data()+at),n);at+=n;if(value.find('\0')!=string::npos)ok=false;return value;};
        auto path=text();if(!ok || path.empty())return false;prefix.assign(data.data(),data.data()+at);image=text();auto mask=word();
        if(!ok || mask>1)return false;
        masked=mask!=0;
        return ok && at==data.size();
    }
    vector<uint8_t> write() const
    {
        auto out=prefix;auto word=[&](uint32_t n){for(unsigned i=0;i<4;++i)out.push_back(uint8_t(n>>(i*8)));};
        auto text=[&](const string& s){word(unsigned(s.size()));out.insert(out.end(),s.begin(),s.end());};
        text(image);word(masked);return out;
    }
};

class MaterialEditorDialog final : public wxDialog
{
public:
    MaterialEditorDialog(wxWindow* parent,const wxString& source,const MaterialState& state,const wxArrayString& choices):
        wxDialog(parent,wxID_ANY,wxS("Wall and fence material"),wxDefaultPosition,wxSize(1060,720),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),
        source_(source),state_(state)
    {
        SetMinSize(wxSize(870,580));auto* root=new wxBoxSizer(wxVERTICAL);
        auto* note=new wxStaticText(this,wxID_ANY,wxS("Choose a single indexed PNG using the selected family palette.\n"
            "Use opaque artwork for walls and transparent index 0 for full-height blocking fences."));
        root->Add(note,0,wxEXPAND|wxALL,10);auto* base=new wxBoxSizer(wxHORIZONTAL);
        base->Add(new wxStaticText(this,wxID_ANY,wxS("Base image")),0,wxALIGN_CENTER_VERTICAL|wxRIGHT,8);
        image_=new wxComboBox(this,wxID_ANY,wxString::FromUTF8(state.image),wxDefaultPosition,wxDefaultSize,choices,wxCB_DROPDOWN);base->Add(image_,1,wxRIGHT,10);
        masked_=new wxCheckBox(this,wxID_ANY,wxS("Index-0 fence"));masked_->SetValue(state.masked);base->Add(masked_,0,wxALIGN_CENTER_VERTICAL);root->Add(base,0,wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM,10);
        auto* body=new wxBoxSizer(wxHORIZONTAL);
        auto* preview=new wxBoxSizer(wxVERTICAL);canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(320,380));canvas_->SetMinSize(wxSize(280,300));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);preview->Add(canvas_,1,wxEXPAND);
        status_=new wxStaticText(this,wxID_ANY,wxS("Compile preview to see this material."));preview->Add(status_,0,wxTOP|wxBOTTOM,8);
        auto* controls=new wxBoxSizer(wxHORIZONTAL);button(controls,"Compile preview",[this](){wxString error;if(!compile(error))report(this,error,true);});
        preview->Add(controls,0,wxBOTTOM,5);body->Add(preview,1,wxEXPAND);
        root->Add(body,1,wxEXPAND|wxLEFT|wxRIGHT,10);auto* buttons=CreateButtonSizer(wxOK|wxCANCEL);FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(buttons,0,wxALIGN_RIGHT|wxALL,10);SetSizer(root);
        canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(canvas_);draw(dc);});
        image_->Bind(wxEVT_TEXT,[this](wxCommandEvent&){invalidate();});masked_->Bind(wxEVT_CHECKBOX,[this](wxCommandEvent&){invalidate();});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString error;if(compile(error))EndModal(wxID_OK);else report(this,error,true);},wxID_OK);
    }
    bool capture(MaterialState& out)
    {
        out=state_;out.image=image_->GetValue().utf8_string();out.masked=masked_->GetValue();
        return !out.image.empty() && out.image.size()<=1024;
    }
    bool compile(wxString& error)
    {
        MaterialState current;if(!capture(current)){error=wxS("Check the indexed image path.");return false;}
        struct Files{wxString input=wxFileName::CreateTempFileName(wxS("ssa-material-")),output=wxFileName::CreateTempFileName(wxS("ssa-material-preview-"));~Files(){wxRemoveFile(input);wxRemoveFile(output);}} files;
        auto bytes=current.write();wxFile out(files.input,wxFile::write);if(!out.IsOpened() || out.Write(bytes.data(),bytes.size())!=bytes.size() || !out.Flush() || !out.Close()){error=wxS("Unable to write material preview input.");return false;}
        wxWindowDisabler guard;
        if(!run({wxS("material-editor-preview"),source_,wxS("--source"),files.input,wxS("--output"),files.output},error))return false;
        ZipArchive preview;if(!preview.open(files.output.utf8_string())){error=wxS("Unable to read compiled material preview.");return false;}
        auto* entry=preview.entryAtPath("00.png");
        if(!entry){error=wxS("Missing preview image.");return false;}
        wxMemoryInputStream stream(entry->rawData(),entry->size());wxImage image(stream,wxBITMAP_TYPE_PNG);
        if(!image.IsOk() || image.GetWidth()>512 || image.GetHeight()>512){error=wxS("Invalid preview image.");return false;}
        preview_=image;
        status_->SetLabel(wxString::Format(wxS("%d x %d"),image.GetWidth(),image.GetHeight()));
        canvas_->Refresh();return true;
    }
    bool exercise(const wxString& screenshot)
    {
        image_->SetValue(wxS("images/next.png"));
        wxString error;if(!compile(error)){global::error=error.utf8_string();return false;}
        Layout();wxBitmap bitmap(canvas_->GetClientSize());wxMemoryDC dc(bitmap);draw(dc);dc.SelectObject(wxNullBitmap);
        if(!bitmap.ConvertToImage().SaveFile(screenshot,wxBITMAP_TYPE_PNG))return false;
        return true;
    }
private:
    wxString source_;MaterialState state_;wxComboBox* image_=nullptr;wxCheckBox* masked_=nullptr;
    wxPanel* canvas_=nullptr;wxStaticText* status_=nullptr;wxImage preview_;
    template<typename F>void button(wxBoxSizer* row,const char* name,F callback){auto* b=new wxButton(this,wxID_ANY,wxString::FromUTF8(name));row->Add(b,0,wxRIGHT,4);b->Bind(wxEVT_BUTTON,[callback](wxCommandEvent&){callback();});}
    void invalidate(){preview_=wxImage();status_->SetLabel(wxS("Compile preview after editing."));canvas_->Refresh();}
    void draw(wxDC& dc)
    {
        dc.SetBackground(wxBrush(wxColour(42,42,46)));dc.Clear();auto size=canvas_->GetClientSize();
        for(int y=0;y<size.y;y+=12)for(int x=0;x<size.x;x+=12){int shade=((x+y)/12)%2?60:78;dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour(shade,shade,shade)));dc.DrawRectangle(x,y,12,12);}
        if(!preview_.IsOk())return;
        auto image=preview_;double scale=std::min(4.0,std::min(double(size.x-20)/image.GetWidth(),double(size.y-20)/image.GetHeight()));
        int w=std::max(1,int(image.GetWidth()*scale)),h=std::max(1,int(image.GetHeight()*scale));dc.DrawBitmap(wxBitmap(image.Scale(w,h,wxIMAGE_QUALITY_NEAREST)),(size.x-w)/2,(size.y-h)/2,true);
    }
};

bool readMaterialModel(const wxString& path,MaterialState& state,wxArrayString& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");auto* list=archive.entryAtPath("images.txt");
    if(!data || !list || !state.read(data->data()))return false;choices=wxSplit(wxString::FromUTF8(list->data().asString()),'\n');return true;
}
void editMaterial(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();
    if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a material definition first."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-material-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-material-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("material-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    MaterialState state;wxArrayString choices;if(!readMaterialModel(files.model,state,choices)){report(window,wxS("Invalid material snapshot."),true);return;}
    MaterialEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    auto bytes=state.write();wxFile out(files.state,wxFile::write);if(!out.IsOpened() || out.Write(bytes.data(),bytes.size())!=bytes.size() || !out.Flush() || !out.Close()){report(window,wxS("Unable to write material changes."),true);return;}
    if(project(window,true)!=root)return;operate(window,root,{wxS("material-editor-save"),root,wxS("--source"),files.state});
}

bool materialEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_MATERIAL_TEST_PROJECT"),&folder))return true;
    if(!wxGetEnv(wxS("SSA_MATERIAL_TEST_ARCHIVE"),&packed))return false;unsigned i=0;
    for(const auto& source:{folder,packed})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/material-model-")),request=directory+wxS("/material-state.bin");wxString message;
        if(!run({wxS("material-editor-open"),source,wxS("--name"),wxS("definitions/material/wall.material.json"),wxS("--output"),model},message))return false;
        MaterialState state;wxArrayString choices;if(!readMaterialModel(model,state,choices))return false;
        MaterialEditorDialog dialog(maineditor::window(),source,state,choices);
        if(!dialog.exercise(directory+wxString::Format(wxS("/material-preview-%u.png"),i++)) || !dialog.capture(state))return false;
        auto bytes=state.write();wxFile out(request,wxFile::write);if(!out.IsOpened() || out.Write(bytes.data(),bytes.size())!=bytes.size() || !out.Flush() || !out.Close())return false;
        if(!run({wxS("material-editor-save"),source,wxS("--source"),request},message)){global::error=message.utf8_string();return false;}
        if(!openProjectPath(source))return false;auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath("resources/textures/SSAWALL.png") || !manager()->closeArchive(archive))return false;
        if(run({wxS("material-editor-save"),source,wxS("--source"),request},message))return false;
        model=wxFileName::CreateTempFileName(directory+wxS("/material-reopened-"));
        if(!run({wxS("material-editor-open"),source,wxS("--name"),wxS("definitions/material/wall.material.json"),wxS("--output"),model},message) || !readMaterialModel(model,state,choices) || state.image!="images/next.png")return false;
    }
    wxFile report_file(directory+wxS("/material-editor-result.txt"),wxFile::write);return report_file.IsOpened() && report_file.Write(wxS("PASS: static material image, compiler preview, folder/GRO save/reopen, resource refresh and stale rejection\n"));
}
}
