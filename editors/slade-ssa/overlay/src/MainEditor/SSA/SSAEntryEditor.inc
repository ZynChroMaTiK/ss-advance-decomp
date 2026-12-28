namespace
{
struct EntryTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct EntryState
{
    vector<uint8_t> prefix;string kind;vector<EntryTable> tables;
    static vector<EntryTable> layout(const string& kind)
    {
        if(kind=="sky")return {{"fields",2,1,{}}};
        if(kind=="map")return {{"fields",2,11,{}},{"weapons",3,10,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSAEED02",8))return false;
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
bool readEntryModel(const wxString& path,EntryState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"images","skies","families"}){auto* entry=archive.entryAtPath(string(name)+".txt");if(!entry || entry->size()>4*1024*1024)return false;choices[name]=wxSplit(wxString::FromUTF8(entry->data().asString()),'\n');}return true;
}
bool writeEntryRequest(const wxString& path,const EntryState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class EntryEditorDialog final : public wxDialog
{
public:
    EntryEditorDialog(wxWindow* parent,const wxString& source,const EntryState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Sky and map-entry settings"),wxDefaultPosition,wxSize(960,760),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state)
    {
        SetMinSize(wxSize(850,660));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Skies are stationary, opaque 640x120 indexed panoramas using each referencing map's palette.\n"
            "A blank map sky uses the original fallback. Title override controls the level title (up to 63 ASCII characters).\n"
            "Enable a loadout to set starting inventory; campaign carry/reset policy still applies. Weapon IDs follow SSA's original slots.\n"
            "Knife ownership is fixed. Slots 1/2 use unlimited ammunition; empty finite ammo means zero.\n"
            "Family/profile changes compile the selected map. Palette and source path are read-only; artwork is never remapped.\n"
            "Editor preview resources are separate: use Choose Map Texture Resources for the matching family.")),0,wxALL|wxEXPAND,10);
        auto* tabs=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<state.tables.size();++i)
        {
            const auto& table=state.tables[i];auto* grid=new wxGrid(tabs,wxID_ANY);grids_.push_back(grid);grid->CreateGrid(int(table.rows.size()),table.columns);
            const vector<string> labels=i?vector<string>{"Original weapon ID","Owned","Starting ammo"}:vector<string>{"Property","Value"};
            for(unsigned c=0;c<table.columns;++c){grid->SetColLabelValue(c,wxString::FromUTF8(labels[c]));grid->SetColSize(c,i?220:c?590:210);}
            for(unsigned r=0;r<table.rows.size();++r)
            {
                const auto& row=table.rows[r];for(unsigned c=0;c<row.size();++c)grid->SetCellValue(r,c,wxString::FromUTF8(row[c]));grid->SetReadOnly(r,0);
                auto choice=[&](const wxArrayString& items){grid->SetCellEditor(r,1,new wxGridCellChoiceEditor(items,true));};
                if(i){choice({wxS("true"),wxS("false")});if(r==0)grid->SetReadOnly(r,1);if(r<2)grid->SetReadOnly(r,2);}
                else if(row[0]=="image")choice(choices.at("images"));
                else if(row[0]=="sky"){auto items=choices.at("skies");items.Insert(wxEmptyString,0);choice(items);}
                else if(row[0]=="family")choice(choices.at("families"));
                else if(row[0]=="spatialProfile")choice({wxS("bsp"),wxS("sector-tree")});
                else if(row[0]=="palette" || row[0]=="sourceMap")grid->SetReadOnly(r,1);
                else if(row[0]=="loadout" || row[0]=="titleOverride")choice({wxS("true"),wxS("false")});
                else if(row[0]=="title"){grid->SetCellEditor(r,1,new wxGridCellAutoWrapStringEditor());grid->SetCellRenderer(r,1,new wxGridCellAutoWrapStringRenderer());grid->SetRowSize(r,60);}

            }
            grid->Bind(wxEVT_GRID_CELL_CHANGED,[this](wxGridEvent& e){image_=wxImage();canvas_->Refresh();e.Skip();});tabs->AddPage(grid,i?wxS("Starting weapons"):wxS("Settings"));
        }
        root->Add(tabs,1,wxALL|wxEXPAND,10);canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(640,150));canvas_->SetMinSize(wxSize(640,150));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);root->Add(canvas_,0,wxALL|wxEXPAND,10);
        canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(canvas_);dc.SetBackground(wxBrush(wxColour(32,32,32)));dc.Clear();if(image_.IsOk())dc.DrawBitmap(wxBitmap(image_),(canvas_->GetClientSize().x-640)/2,15);});
        auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate changes"));auto* preview=new wxButton(this,wxID_ANY,wxS("Preview sky"));bottom->Add(validate,0,wxRIGHT,8);bottom->Add(preview);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});preview->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(!check(message,true))report(this,message,true);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(EntryState& out)
    {
        out=state_;for(unsigned i=0;i<grids_.size();++i){auto* grid=grids_[i];grid->SaveEditControlValue();auto& table=out.tables[i];if(grid->GetNumberRows()!=int(table.rows.size()))return false;
            for(unsigned r=0;r<table.rows.size();++r)for(unsigned c=0;c<table.columns;++c){auto text=grid->GetCellValue(r,c).utf8_string();if(text.size()>1024 || text.find('\0')!=string::npos || (!c && text!=table.rows[r][c]))return false;table.rows[r][c]=text;}}
        return out.write().size()<=65536;
    }
    bool check(wxString& message,bool preview=false)
    {
        EntryState current;if(!capture(current)){message=wxS("Invalid settings table.");return false;}
        struct Files{wxString input=wxFileName::CreateTempFileName(wxS("ssa-entry-check-")),output=wxFileName::CreateTempFileName(wxS("ssa-entry-preview-"));~Files(){wxRemoveFile(input);wxRemoveFile(output);}} files;
        if(!writeEntryRequest(files.input,current))return false;vector<wxString> args={preview?wxS("entry-editor-preview"):wxS("entry-editor-check"),source_,wxS("--source"),files.input};if(preview)args.insert(args.end(),{wxS("--output"),files.output});
        wxWindowDisabler guard;if(!run(args,message))return false;
        if(preview){ZipArchive archive;if(!archive.open(files.output.utf8_string()))return false;auto* entry=archive.entryAtPath("preview.png");if(!entry)return false;wxMemoryInputStream stream(entry->rawData(),entry->size());wxImage image(stream,wxBITMAP_TYPE_PNG);if(!image.IsOk() || image.GetWidth()!=640 || image.GetHeight()!=120)return false;image_=image;canvas_->Refresh();}return true;
    }
    bool exercise(const wxString& screenshot)
    {
        wxString message;
        if(state_.kind=="sky"){grids_[0]->SetCellValue(0,1,wxS("images/missing.png"));if(check(message))return false;grids_[0]->SetCellValue(0,1,wxS("images/sky-next.png"));}
        else{
            auto* g=grids_[0];g->SetCellValue(0,1,wxS("true"));g->SetCellValue(1,1,wxS("Edited arrival"));g->SetCellValue(2,1,wxS("campaign:sky/panorama"));g->SetCellValue(3,1,wxS("true"));g->SetCellValue(4,1,wxS("3"));g->SetCellValue(5,1,wxS("150"));g->SetCellValue(6,1,wxS("50"));
            if(check(message))return false;
            g->SetCellValue(7,1,wxS("campaign:family/next"));g->SetCellValue(8,1,wxS("sector-tree"));
            if(!g->IsReadOnly(9,1) || !g->IsReadOnly(10,1))return false;
            grids_[1]->SetCellValue(2,1,wxS("true"));grids_[1]->SetCellValue(2,2,wxS("101"));if(check(message))return false;grids_[1]->SetCellValue(2,2,wxS("40"));}
        if(!check(message,true)){global::error=message.utf8_string();return false;}return image_.SaveFile(screenshot,wxBITMAP_TYPE_PNG);
    }
private:
    wxString source_;EntryState state_;vector<wxGrid*> grids_;wxPanel* canvas_=nullptr;wxImage image_;
};
void editEntry(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered sky or map definition."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-entry-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-entry-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("entry-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    EntryState state;AudioChoices choices;if(!readEntryModel(files.model,state,choices)){report(window,wxS("Invalid entry snapshot."),true);return;}EntryEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeEntryRequest(files.state,state)){report(window,wxS("Unable to write entry settings."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("entry-editor-save"),root,wxS("--source"),files.state});
}
bool entryEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_ENTRY_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_ENTRY_TEST_ARCHIVE"),&packed))return false;unsigned index=0;
    for(const auto& source:{folder,packed})for(const auto* path:{"definitions/sky/panorama.sky.json","definitions/map/first.map.json"})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/entry-model-")),request=directory+wxS("/entry-state.bin");wxString message;
        auto fail=[&](const char* step){wxFile f(directory+wxS("/entry-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+source+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("entry-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open/save");
        EntryState state;AudioChoices choices;if(!readEntryModel(model,state,choices))return fail("model");EntryEditorDialog dialog(maineditor::window(),source,state,choices);
        if(!dialog.exercise(directory+wxString::Format(wxS("/entry-preview-%u.png"),index++)) || !dialog.capture(state) || !writeEntryRequest(request,state))return fail("controls");auto expected=state.tables;
        if(!run({wxS("entry-editor-save"),source,wxS("--source"),request},message))return fail("open/save");
        if(!openProjectPath(source))return fail("open project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !manager()->closeArchive(archive))return fail("reopen archive");
        if(run({wxS("entry-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/entry-reopened-"));
        if(!run({wxS("entry-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readEntryModel(model,state,choices))return fail("reopen model");
        for(unsigned i=0;i<expected.size();++i)if(expected[i].rows!=state.tables[i].rows)return fail("saved values");
    }
    wxFile result(directory+wxS("/entry-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: sky/map-entry controls, compiled previews, fixed palette/source controls, family/profile compilation, invalid image/unusable weapon/ammo rejection, folder/GRO save/reopen and stale rejection\n"));
}
}
