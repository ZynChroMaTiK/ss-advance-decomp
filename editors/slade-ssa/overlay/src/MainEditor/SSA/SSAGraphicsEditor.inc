namespace
{
struct GraphicsTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct GraphicsState
{
    vector<uint8_t> prefix;string kind;vector<GraphicsTable> tables;
    static vector<GraphicsTable> layout(const string& kind)
    {
        if(kind=="graphics")return {{"bindings",2,4096,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>8388608 || memcmp(data.data(),"SSAGED01",8))return false;
        size_t at=40;bool ok=true;
        auto word=[&](){if(at+4>data.size()){ok=false;return uint32_t(0);}auto* p=data.data()+at;at+=4;return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        auto text=[&](){auto n=word();if(!ok || n>1024 || at+n>data.size()){ok=false;return string{};}string value(reinterpret_cast<const char*>(data.data()+at),n);at+=n;if(value.find('\0')!=string::npos)ok=false;return value;};
        auto path=text();kind=text();tables=layout(kind);auto count=word();
        if(!ok || path.empty() || tables.empty() || count!=tables.size())return false;prefix.assign(data.data(),data.data()+at);
        for(auto& table:tables)
        {
            auto name=text();auto columns=word(),rows=word();if(!ok || name!=table.name || columns!=table.columns || rows>table.limit)return false;
            for(unsigned r=0;r<rows;++r){vector<string> row;for(unsigned c=0;c<columns;++c)row.push_back(text());table.rows.push_back(row);}
        }
        return ok && at==data.size();
    }
    vector<uint8_t> write() const
    {
        auto out=prefix;auto word=[&](uint32_t n){for(unsigned i=0;i<4;++i)out.push_back(uint8_t(n>>(i*8)));};
        auto text=[&](const string& s){word(unsigned(s.size()));out.insert(out.end(),s.begin(),s.end());};
        for(auto table:tables){text(table.name);word(table.columns);word(unsigned(table.rows.size()));for(auto row:table.rows)for(auto value:row)text(value);}return out;
    }
};
bool readGraphicsModel(const wxString& path,GraphicsState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"targets","images"}){auto* entry=archive.entryAtPath(string(name)+".txt");if(!entry || entry->size()>4*1024*1024)return false;choices[name]=wxSplit(wxString::FromUTF8(entry->data().asString()),'\n');}return true;
}
bool writeGraphicsRequest(const wxString& path,const GraphicsState& state)
{
    auto bytes=state.write();if(bytes.size()>8388608)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class GraphicsEditorDialog final : public wxDialog
{
public:
    GraphicsEditorDialog(wxWindow* parent,const wxString& source,const wxString& rom,const GraphicsState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Original graphics bindings"),wxDefaultPosition,wxSize(1150,800),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),
        source_(source),rom_(rom),state_(state),choices_(choices)
    {
        SetMinSize(wxSize(900,650));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Assign existing PNGs to original targets. Import Original Assets provides editing references.\n"
            "Dimensions, original palettes, binary transparency, sprite pieces and font metrics stay fixed. Mips are separate targets.\n"
            "Remove a binding to restore fallback; images are preserved. Legacy decal aliases retain their original precedence.\n"
            "Validate checks every binding. Preview shows the selected row: original left, replacement right.")),0,wxALL|wxEXPAND,10);
        grid_=new wxGrid(this,wxID_ANY);grid_->CreateGrid(0,2);grid_->SetColLabelValue(0,wxS("Original target"));grid_->SetColLabelValue(1,wxS("Replacement PNG"));
        grid_->SetColSize(0,360);grid_->SetColSize(1,650);
        // Share the large catalog once per column, not once per binding row.
        for(int c=0;c<2;++c){auto* attr=new wxGridCellAttr();attr->SetEditor(new wxGridCellChoiceEditor(choices_.at(c?"images":"targets"),true));grid_->SetColAttr(c,attr);}
        for(const auto& row:state.tables[0].rows)append(row);
        grid_->Bind(wxEVT_GRID_CELL_CHANGED,[this](wxGridEvent& e){original_=wxImage();replacement_=wxImage();canvas_->Refresh();e.Skip();});root->Add(grid_,1,wxALL|wxEXPAND,10);
        auto* rows=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(this,wxID_ANY,wxS("Add binding"));auto* remove=new wxButton(this,wxID_ANY,wxS("Remove selected binding"));rows->Add(add,0,wxRIGHT,8);rows->Add(remove);root->Add(rows,0,wxLEFT|wxRIGHT,10);
        add->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){append({"",""});});remove->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){int r=grid_->GetGridCursorRow();if(r>=0 && r<grid_->GetNumberRows()){grid_->DeleteRows(r);original_=wxImage();replacement_=wxImage();canvas_->Refresh();}});
        canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(850,260));canvas_->SetMinSize(wxSize(850,260));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);root->Add(canvas_,0,wxALL|wxEXPAND,10);
        canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(canvas_);dc.SetBackground(wxBrush(wxColour(32,32,32)));dc.Clear();int half=canvas_->GetClientSize().x/2;
            auto draw=[&](const wxImage& im,int x){if(!im.IsOk())return;double scale=std::min({1.0,double(half-16)/im.GetWidth(),240.0/im.GetHeight()});int w=int(im.GetWidth()*scale),h=int(im.GetHeight()*scale);dc.DrawBitmap(wxBitmap(im.Scale(w,h,wxIMAGE_QUALITY_NEAREST)),x+(half-w)/2,(260-h)/2,true);};draw(original_,0);draw(replacement_,half);});
        auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate bindings"));auto* preview=new wxButton(this,wxID_ANY,wxS("Preview selected"));bottom->Add(validate,0,wxRIGHT,8);bottom->Add(preview);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});preview->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message,true);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(GraphicsState& out)
    {
        grid_->SaveEditControlValue();if(grid_->GetNumberRows()>4096)return false;out=state_;auto& rows=out.tables[0].rows;rows.clear();
        for(int r=0;r<grid_->GetNumberRows();++r){vector<string> row;for(int c=0;c<2;++c){auto text=grid_->GetCellValue(r,c).utf8_string();if(text.size()>1024 || text.find('\0')!=string::npos)return false;row.push_back(text);}rows.push_back(row);}return out.write().size()<=8388608;
    }
    bool check(wxString& message,bool preview=false)
    {
        GraphicsState current;if(!capture(current)){message=wxS("Invalid binding table size.");return false;}
        struct Files{wxString input=wxFileName::CreateTempFileName(wxS("ssa-graphics-check-")),output=wxFileName::CreateTempFileName(wxS("ssa-graphics-preview-"));~Files(){wxRemoveFile(input);wxRemoveFile(output);}} files;
        if(!writeGraphicsRequest(files.input,current))return false;vector<wxString> args={preview?wxS("graphics-editor-preview"):wxS("graphics-editor-check"),source_,wxS("--rom"),rom_,wxS("--source"),files.input};
        if(preview)args.insert(args.end(),{wxS("--output"),files.output,wxS("--name"),wxString::Format(wxS("%d"),grid_->GetGridCursorRow())});
        wxWindowDisabler guard;if(!run(args,message))return false;
        if(preview){ZipArchive archive;if(!archive.open(files.output.utf8_string()))return false;
            auto read=[&](const char* name,wxImage& out){auto* entry=archive.entryAtPath(name);if(!entry || entry->size()>8*1024*1024)return false;wxMemoryInputStream stream(entry->rawData(),entry->size());wxImage im(stream,wxBITMAP_TYPE_PNG);if(!im.IsOk() || im.GetWidth()<1 || im.GetWidth()>2048 || im.GetHeight()<1 || im.GetHeight()>2048)return false;out=im;return true;};
            if(!read("original.png",original_) || !read("replacement.png",replacement_))return false;canvas_->Refresh();}return true;
    }
    bool exercise(const wxString& screenshot)
    {
        wxString message;int count=grid_->GetNumberRows();for(int r=count;r<=4096;++r)append({"",""});GraphicsState bound;if(grid_->GetNumberRows()!=4096 || !capture(bound))return false;if(count<4096)grid_->DeleteRows(count,4096-count);
        append({"wall/egypt/000/0","images/edited-wall.png"});if(check(message))return false;grid_->DeleteRows(grid_->GetNumberRows()-1);
        int row=-1;for(int r=0;r<grid_->GetNumberRows();++r)if(grid_->GetCellValue(r,0)==wxS("wall/egypt/000/0"))row=r;if(row<0)return false;
        auto prior=grid_->GetCellValue(row,0);grid_->SetCellValue(row,0,wxS("wall/unknown/000/0"));if(check(message))return false;grid_->SetCellValue(row,0,prior);
        grid_->SetCellValue(row,1,wxS("images/edited-wall.png"));grid_->SetGridCursor(row,1);
        if(!check(message,true)){global::error=message.utf8_string();return false;}return replacement_.SaveFile(screenshot,wxBITMAP_TYPE_PNG);
    }
private:
    wxString source_,rom_;GraphicsState state_;AudioChoices choices_;wxGrid* grid_=nullptr;wxPanel* canvas_=nullptr;wxImage original_,replacement_;
    void append(const vector<string>& row){if(grid_->GetNumberRows()>=4096)return;int r=grid_->GetNumberRows();grid_->AppendRows();for(int c=0;c<2;++c){grid_->SetCellValue(r,c,wxString::FromUTF8(row[c]));}}
};
void editGraphics(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;
    wxFileDialog rom(window,wxS("Select your original SSA ROM"),{},{},wxS("GBA ROM (*.gba)|*.gba"),wxFD_OPEN|wxFD_FILE_MUST_EXIST);if(rom.ShowModal()!=wxID_OK)return;
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-graphics-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-graphics-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("graphics-editor-open"),root,wxS("--rom"),rom.GetPath(),wxS("--output"),files.model},message)){report(window,message,true);return;}
    GraphicsState state;AudioChoices choices;if(!readGraphicsModel(files.model,state,choices)){report(window,wxS("Invalid graphics snapshot."),true);return;}GraphicsEditorDialog dialog(window,root,rom.GetPath(),state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeGraphicsRequest(files.state,state)){report(window,wxS("Unable to write graphics bindings."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("graphics-editor-save"),root,wxS("--rom"),rom.GetPath(),wxS("--source"),files.state});
}
bool graphicsEditorIntegration(const wxString& directory)
{
    wxString folder,packed,rom;if(!wxGetEnv(wxS("SSA_GRAPHICS_EDITOR_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_GRAPHICS_EDITOR_ARCHIVE"),&packed) || !wxGetEnv(wxS("SSA_GRAPHICS_EDITOR_ROM"),&rom))return false;unsigned index=0;
    for(const auto& source:{folder,packed}){
        auto model=wxFileName::CreateTempFileName(directory+wxS("/graphics-model-")),request=directory+wxS("/graphics-state.bin");wxString message;
        auto fail=[&](const char* step){wxFile f(directory+wxS("/graphics-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+source+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("graphics-editor-open"),source,wxS("--rom"),rom,wxS("--output"),model},message))return fail("open");
        GraphicsState state;AudioChoices choices;if(!readGraphicsModel(model,state,choices))return fail("model");GraphicsEditorDialog dialog(maineditor::window(),source,rom,state,choices);
        if(!dialog.exercise(directory+wxString::Format(wxS("/graphics-preview-%u.png"),index++)) || !dialog.capture(state) || !writeGraphicsRequest(request,state))return fail("controls");auto expected=state.tables;
        if(!run({wxS("graphics-editor-save"),source,wxS("--rom"),rom,wxS("--source"),request},message))return fail("save");
        if(!openProjectPath(source))return fail("open project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath("mod.json") || !manager()->closeArchive(archive))return fail("reopen archive");
        if(run({wxS("graphics-editor-save"),source,wxS("--rom"),rom,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/graphics-reopened-"));
        if(!run({wxS("graphics-editor-open"),source,wxS("--rom"),rom,wxS("--output"),model},message) || !readGraphicsModel(model,state,choices))return fail("reopen model");
        if(expected[0].rows!=state.tables[0].rows)return fail("saved values");
    }
    wxFile result(directory+wxS("/graphics-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: original graphics grid, duplicate/unknown targets, original/replacement preview, folder/GRO save/reopen and stale rejection\n"));
}
}
