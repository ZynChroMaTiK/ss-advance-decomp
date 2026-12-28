namespace
{
struct FamilyState
{
    vector<uint8_t> prefix;vector<vector<string>> rows[2];
    bool read(const MemChunk& data)
    {
        if(data.size()<52 || data.size()>1024*1024 || memcmp(data.data(),"SSAFED01",8))return false;
        size_t at=40;bool ok=true;
        auto word=[&](){if(at+4>data.size()){ok=false;return uint32_t(0);}auto* p=data.data()+at;at+=4;return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        auto text=[&](){auto n=word();if(!ok || n>1024 || at+n>data.size()){ok=false;return string{};}string value(reinterpret_cast<const char*>(data.data()+at),n);at+=n;if(value.find('\0')!=string::npos)ok=false;return value;};
        auto path=text();if(!ok || path.empty())return false;prefix.assign(data.data(),data.data()+at);
        for(auto& table:rows){table.clear();auto count=word();if(!ok || count>4096)return false;for(unsigned r=0;r<count;++r)table.push_back({text(),text()});}
        return ok && at==data.size();
    }
    vector<uint8_t> write() const
    {
        auto out=prefix;auto word=[&](uint32_t n){for(unsigned i=0;i<4;++i)out.push_back(uint8_t(n>>(i*8)));};
        auto text=[&](const string& value){word(unsigned(value.size()));out.insert(out.end(),value.begin(),value.end());};
        for(auto table:rows){word(unsigned(table.size()));for(auto row:table){text(row[0]);text(row[1]);}}return out;
    }
};
bool readFamilyModel(const wxString& path,FamilyState& state,wxArrayString& choices,wxString& palette,bool& active)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");auto* list=archive.entryAtPath("materials.txt");
    auto* pal=archive.entryAtPath("palette.txt");auto* selected=archive.entryAtPath("active.txt");
    if(!data || !list || !pal || !selected || list->size()>4*1024*1024 || pal->size()>1024 || selected->size()!=1 || !state.read(data->data()))return false;
    choices=wxSplit(wxString::FromUTF8(list->data().asString()),'\n');palette=wxString::FromUTF8(pal->data().asString());active=selected->data().asString()=="1";return true;
}
bool writeFamilyRequest(const wxString& path,const FamilyState& state)
{
    auto bytes=state.write();if(bytes.size()>1024*1024)return false;wxFile out(path,wxFile::write);
    return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class FamilyEditorDialog final : public wxDialog
{
public:
    FamilyEditorDialog(wxWindow* parent,const wxString& source,const FamilyState& state,const wxArrayString& choices,const wxString& palette,bool active):
        wxDialog(parent,wxID_ANY,wxS("Texture family bindings"),wxDefaultPosition,wxSize(1100,650),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state),choices_(choices)
    {
        SetMinSize(wxSize(900,520));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Palette: ")+palette+(active?wxS("  |  Active editor family"):wxS("  |  Inactive family"))),0,wxALL,10);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Names organize materials; aliases are the 1..8 character names used on map walls and switch states.\n"
            "Used aliases cannot be removed. All bound artwork must match this palette. Edit images and animations through their existing editors.\n"
            "Apply refreshes active-family texture previews. Compile maps afterward to check placement, switch states and runtime limits.")),0,wxLEFT|wxRIGHT|wxBOTTOM|wxEXPAND,10);
        auto* body=new wxBoxSizer(wxHORIZONTAL);tabs_=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<2;++i)
        {
            auto* panel=new wxPanel(tabs_);auto* column=new wxBoxSizer(wxVERTICAL);grids_[i]=new wxGrid(panel,wxID_ANY);auto* grid=grids_[i];grid->CreateGrid(0,2);
            grid->SetColLabelValue(0,i?wxS("Map alias"):wxS("Material name"));grid->SetColLabelValue(1,wxS("Material asset"));grid->SetColSize(0,180);grid->SetColSize(1,390);column->Add(grid,1,wxEXPAND|wxALL,5);
            for(auto row:state.rows[i])append(i,row);
            auto* controls=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(panel,wxID_ANY,wxS("Add binding"));auto* remove=new wxButton(panel,wxID_ANY,wxS("Remove selected"));controls->Add(add,0,wxRIGHT,5);controls->Add(remove);column->Add(controls,0,wxALL,5);
            add->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){append(i,{"",""});invalidate();});
            remove->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){int r=grids_[i]->GetGridCursorRow();if(r>=0 && r<grids_[i]->GetNumberRows())grids_[i]->DeleteRows(r);invalidate();});
            grid->Bind(wxEVT_GRID_CELL_CHANGED,[this](wxGridEvent& e){invalidate();e.Skip();});grid->Bind(wxEVT_GRID_SELECT_CELL,[this](wxGridEvent& e){invalidate();e.Skip();});
            panel->SetSizer(column);tabs_->AddPage(panel,i?wxS("Map aliases"):wxS("Material names"));
        }
        tabs_->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED,[this](wxBookCtrlEvent& e){invalidate();e.Skip();});body->Add(tabs_,1,wxEXPAND|wxRIGHT,10);
        auto* preview=new wxBoxSizer(wxVERTICAL);canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(300,320));canvas_->SetMinSize(wxSize(280,280));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);preview->Add(canvas_,1,wxEXPAND);
        status_=new wxStaticText(this,wxID_ANY,wxS("Select a binding, then compile its preview."));preview->Add(status_,0,wxTOP|wxBOTTOM,8);auto* button=new wxButton(this,wxID_ANY,wxS("Preview selected"));preview->Add(button);
        button->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(!check(message,true))report(this,message,true);});body->Add(preview,0,wxEXPAND);root->Add(body,1,wxEXPAND|wxLEFT|wxRIGHT,10);
        auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate family"));bottom->Add(validate);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxEXPAND|wxALL,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
        canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(canvas_);draw(dc);});
    }
    bool capture(FamilyState& out)
    {
        out=state_;for(unsigned i=0;i<2;++i)
        {
            auto* grid=grids_[i];grid->SaveEditControlValue();out.rows[i].clear();if(grid->GetNumberRows()>4096)return false;
            for(int r=0;r<grid->GetNumberRows();++r){vector<string> row;for(int c=0;c<2;++c){auto value=grid->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos)return false;row.push_back(value);}out.rows[i].push_back(row);}
        }
        return out.write().size()<=1024*1024;
    }
    bool check(wxString& message,bool preview=false)
    {
        FamilyState current;if(!capture(current)){message=wxS("Family table exceeds the editor limits.");return false;}
        struct Files{wxString input=wxFileName::CreateTempFileName(wxS("ssa-family-check-")),output=wxFileName::CreateTempFileName(wxS("ssa-family-preview-"));~Files(){wxRemoveFile(input);wxRemoveFile(output);}} files;
        if(!writeFamilyRequest(files.input,current)){message=wxS("Unable to write family request.");return false;}
        vector<wxString> args={preview?wxS("family-editor-preview"):wxS("family-editor-check"),source_,wxS("--source"),files.input};
        if(preview)
        {
            auto* grid=grids_[tabs_->GetSelection()];int r=grid->GetGridCursorRow();if(r<0 || r>=grid->GetNumberRows()){message=wxS("Select a material binding first.");return false;}
            args.insert(args.end(),{wxS("--name"),grid->GetCellValue(r,1),wxS("--output"),files.output});
        }
        wxWindowDisabler guard;if(!run(args,message))return false;
        if(preview)
        {
            ZipArchive archive;if(!archive.open(files.output.utf8_string()))return false;auto* entry=archive.entryAtPath("preview.png");if(!entry)return false;
            wxMemoryInputStream stream(entry->rawData(),entry->size());wxImage image(stream,wxBITMAP_TYPE_PNG);
            if(!image.IsOk() || image.GetWidth()>512 || image.GetHeight()>512){message=wxS("Invalid compiled family preview.");return false;}
            image_=image;status_->SetLabel(wxString::Format(wxS("%d x %d | compiled base frame"),image.GetWidth(),image.GetHeight()));canvas_->Refresh();
        }
        return true;
    }
    bool exercise(const wxString& screenshot)
    {
        wxString message;FamilyState current;if(!capture(current) || current.rows[1].size()!=2)return false;
        grids_[1]->SetCellValue(0,0,wxS("RENAMED"));if(check(message))return false;grids_[1]->SetCellValue(0,0,wxS("SSAWALL"));
        append(1,{"ssawall","families:material/next"});if(check(message))return false;grids_[1]->DeleteRows(grids_[1]->GetNumberRows()-1);
        grids_[0]->SetCellValue(0,1,wxS("families:material/next"));grids_[1]->SetCellValue(0,1,wxS("families:material/next"));
        grids_[1]->DeleteRows(1);append(1,{"NEW","families:material/next"});append(0,{"accent","families:material/wall"});
        tabs_->SetSelection(1);grids_[1]->SetGridCursor(0,0);if(!check(message,true)){global::error=message.utf8_string();return false;}
        Layout();wxBitmap bitmap(canvas_->GetClientSize());wxMemoryDC dc(bitmap);draw(dc);dc.SelectObject(wxNullBitmap);
        return bitmap.ConvertToImage().SaveFile(screenshot,wxBITMAP_TYPE_PNG) && capture(current) && current.rows[1].size()==2;
    }
private:
    wxString source_;FamilyState state_;wxArrayString choices_;wxGrid* grids_[2]{};wxNotebook* tabs_=nullptr;wxPanel* canvas_=nullptr;wxStaticText* status_=nullptr;wxImage image_;
    void append(unsigned index,const vector<string>& row)
    {
        auto* grid=grids_[index];if(grid->GetNumberRows()>=4096 || row.size()!=2)return;int r=grid->GetNumberRows();grid->AppendRows();
        grid->SetCellValue(r,0,wxString::FromUTF8(row[0]));grid->SetCellValue(r,1,wxString::FromUTF8(row[1]));grid->SetCellEditor(r,1,new wxGridCellChoiceEditor(choices_,true));
    }
    void invalidate(){image_=wxImage();if(status_)status_->SetLabel(wxS("Compile preview after selecting or editing."));if(canvas_)canvas_->Refresh();}
    void draw(wxDC& dc)
    {
        dc.SetBackground(wxBrush(wxColour(42,42,46)));dc.Clear();auto size=canvas_->GetClientSize();
        for(int y=0;y<size.y;y+=12)for(int x=0;x<size.x;x+=12){int shade=((x+y)/12)%2?60:78;dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour(shade,shade,shade)));dc.DrawRectangle(x,y,12,12);}
        if(!image_.IsOk())return;double scale=std::min(4.0,std::min(double(size.x-20)/image_.GetWidth(),double(size.y-20)/image_.GetHeight()));
        int w=std::max(1,int(image_.GetWidth()*scale)),h=std::max(1,int(image_.GetHeight()*scale));dc.DrawBitmap(wxBitmap(image_.Scale(w,h,wxIMAGE_QUALITY_NEAREST)),(size.x-w)/2,(size.y-h)/2,true);
    }
};
void editFamily(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();
    if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered family definition first."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-family-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-family-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("family-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    FamilyState state;wxArrayString choices;wxString palette;bool active;if(!readFamilyModel(files.model,state,choices,palette,active)){report(window,wxS("Invalid family snapshot."),true);return;}
    FamilyEditorDialog dialog(window,root,state,choices,palette,active);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeFamilyRequest(files.state,state)){report(window,wxS("Unable to write family changes."),true);return;}
    if(project(window,true)!=root)return;operate(window,root,{wxS("family-editor-save"),root,wxS("--source"),files.state});
}
bool familyEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_FAMILY_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_FAMILY_TEST_ARCHIVE"),&packed))return false;unsigned index=0;
    for(const auto& source:{folder,packed})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/family-model-")),request=directory+wxS("/family-state.bin");wxString message,palette;bool active;
        auto fail=[&](const char* stage){wxFile result(directory+wxS("/family-editor-result.txt"),wxFile::write);if(result.IsOpened())result.Write(wxS("FAIL: ")+wxString::FromUTF8(stage)+wxS("\n")+source+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("family-editor-open"),source,wxS("--name"),wxS("definitions/family/main.family.json"),wxS("--output"),model},message))return fail("open snapshot");
        FamilyState state;wxArrayString choices;if(!readFamilyModel(model,state,choices,palette,active) || !active)return fail("read snapshot");
        FamilyEditorDialog dialog(maineditor::window(),source,state,choices,palette,active);
        if(!dialog.exercise(directory+wxString::Format(wxS("/family-preview-%u.png"),index++)) || !dialog.capture(state) || !writeFamilyRequest(request,state))return fail("exercise controls");auto expected=state;
        if(!run({wxS("family-editor-save"),source,wxS("--source"),request},message)){global::error=message.utf8_string();return fail("save bindings");}
        if(!openProjectPath(source))return fail("open saved project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath("resources/textures/NEW.png") || archive->entryAtPath("resources/textures/OLD.png") || !manager()->closeArchive(archive))return fail("resource archive contents/close");
        if(run({wxS("family-editor-save"),source,wxS("--source"),request},message))return fail("stale request accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/family-reopened-"));
        if(!run({wxS("family-editor-open"),source,wxS("--name"),wxS("definitions/family/main.family.json"),wxS("--output"),model},message) || !readFamilyModel(model,state,choices,palette,active))return fail("reopen snapshot");
        if(state.rows[0]!=expected.rows[0] || state.rows[1]!=expected.rows[1])return fail("saved row mismatch");
    }
    wxFile result(directory+wxS("/family-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: family grids, material rebinding, alias insertion/removal, used-alias and case-duplicate rejection, compiled preview, folder/GRO save/reopen, resource refresh/removal and stale rejection\n"));
}
}
