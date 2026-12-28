namespace
{
struct EncounterTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct EncounterState
{
    vector<uint8_t> prefix;string kind;vector<EncounterTable> tables;
    static vector<EncounterTable> layout(const string& kind)
    {
        if(kind=="encounters")return {{"events",11,64,{}},{"groups",6,64,{}},{"actors",9,64,{}},{"placements",3,64,{}},{"boss",2,1,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>2097152 || memcmp(data.data(),"SSAEVED2",8))return false;
        size_t at=40;bool ok=true;
        auto word=[&](){if(at+4>data.size()){ok=false;return uint32_t(0);}auto* p=data.data()+at;at+=4;return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        auto text=[&](){auto n=word();if(!ok || n>32768 || at+n>data.size()){ok=false;return string{};}string value(reinterpret_cast<const char*>(data.data()+at),n);at+=n;if(value.find('\0')!=string::npos)ok=false;return value;};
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
bool readEncounterModel(const wxString& path,EncounterState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"sectors","switches","events","groups"})
    {
        auto* list=archive.entryAtPath(string(name)+".txt");if(!list || list->size()>4*1024*1024)return false;
        choices[name]=wxSplit(wxString::FromUTF8(list->data().asString()),'\n');
    }
    return true;
}
bool writeEncounterRequest(const wxString& path,const EncounterState& state)
{
    auto bytes=state.write();if(bytes.size()>2097152)return false;wxFile out(path,wxFile::write);
    return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class EncounterEditorDialog final : public wxDialog
{
public:
    EncounterEditorDialog(wxWindow* parent,const wxString& source,const EncounterState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Events and encounter conditions"),wxDefaultPosition,wxSize(1280,720),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),
        source_(source),state_(state),choices_(choices)
    {
        SetMinSize(wxSize(820,520));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Existing one-shot events and original actor activation conditions. No general scripting or new actor mechanics.\n"
            "Leave all region bounds blank for an unbounded event. Dependency lists use JSON, such as [\"gate\"] or [0] for mover rows.\n"
            "All/Any dependencies retain their existing meanings. Delay and kill conditions use active ticks and existing defeat counts.\n"
            "Choose id: or index: activation sectors; blank or index:65535 means no sector condition. Blank optional cells keep defaults.\n"
            "Event order is fixed (also determines music-event priority). Edit placements and group assignments in the map editor.\n"
            "Boss phases arm two existing one-shot enemy groups. Select both groups or leave both blank; defeated groups do not respawn.")),0,wxALL|wxEXPAND,10);
        tabs_=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<state.tables.size();++i)
        {
            auto table=state.tables[i];auto* panel=new wxPanel(tabs_);auto* body=new wxBoxSizer(wxVERTICAL);
            auto* grid=new wxGrid(panel,wxID_ANY);grid->CreateGrid(0,table.columns);grids_.push_back(grid);
            vector<string> labels;
            if(table.name=="events")labels={"Row","ID","Min X","Min Y","Max X","Max Y","All switches","All events","Any events","Delay ticks","Mover rows"};
            else if(table.name=="groups")labels={"Group","Activation sector","After kills","Delay ticks","After switch","After event"};
            else if(table.name=="actors")labels={"Row","Type","X","Y","Activation sector","After kills","Delay ticks","After switch","After event"};
            else if(table.name=="boss")labels={"Phase 0 encounter group","Phase 1 encounter group"};
            else labels={"Map thing ID","Definition","Group (map editor)"};
            for(unsigned c=0;c<table.columns;++c){grid->SetColLabelValue(c,wxString::FromUTF8(labels[c]));grid->SetColSize(c,table.name=="placements"?320:table.name=="events"?(c==0?50:c>=6 && c<=8?170:c==1?180:90):170);}
            body->Add(grid,1,wxEXPAND|wxALL,6);
            for(auto row:table.rows)append(i,row);
            if(table.name=="events" || table.name=="groups")
            {
                auto* row=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(panel,wxID_ANY,wxS("Add"));auto* remove=new wxButton(panel,wxID_ANY,wxS("Remove last"));
                row->Add(add,0,wxRIGHT,6);row->Add(remove);body->Add(row,0,wxALL,6);
                add->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){append(i,vector<string>(state_.tables[i].columns));});
                remove->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){auto* grid=grids_[i];int r=grid->GetNumberRows()-1;if(r>=0 && r<grid->GetNumberRows())grid->DeleteRows(r);});
            }
            panel->SetSizer(body);wxString label=table.name=="events"?wxS("One-shot events"):table.name=="groups"?wxS("Encounter groups"):table.name=="actors"?wxS("Legacy actor conditions"):table.name=="boss"?wxS("Original boss phases"):wxS("Map assignments (read-only)");
            tabs_->AddPage(panel,label);
        }
        root->Add(tabs_,1,wxEXPAND|wxLEFT|wxRIGHT,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);
        auto* validate=new wxButton(this,wxID_ANY,wxS("Validate events and encounters"));bottom->Add(validate,0,wxRIGHT,10);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));
        FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(EncounterState& out)
    {
        out=state_;
        for(unsigned i=0;i<grids_.size();++i)
        {
            auto* grid=grids_[i];grid->SaveEditControlValue();auto& table=out.tables[i];table.rows.clear();
            if(unsigned(grid->GetNumberRows())>table.limit || ((table.name=="actors" || table.name=="placements") && unsigned(grid->GetNumberRows())!=state_.tables[i].rows.size()))return false;
            for(int r=0;r<grid->GetNumberRows();++r)
            {
                vector<string> row;for(unsigned c=0;c<table.columns;++c){auto value=grid->GetCellValue(r,c).utf8_string();if(value.size()>32768 || value.find('\0')!=string::npos)return false;row.push_back(value);}
                if(table.name=="events" && row[0]!=std::to_string(r))return false;
                if(table.name=="placements" && row!=state_.tables[i].rows[r])return false;
                if(table.name=="actors")for(unsigned c=0;c<4;++c)if(row[c]!=state_.tables[i].rows[r][c])return false;
                table.rows.push_back(row);
            }
        }
        return out.write().size()<=2097152;
    }
    bool check(wxString& message)
    {
        EncounterState current;if(!capture(current)){message=wxS("Invalid encounter table size or row identity.");return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-encounter-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writeEncounterRequest(request.path,current)){message=wxS("Unable to write encounter settings.");return false;}
        wxWindowDisabler guard;return run({wxS("encounter-editor-check"),source_,wxS("--source"),request.path},message);
    }
    bool exercise()
    {
        wxString message;EncounterState value;if(!capture(value))return false;
        if(!state_.tables[4].rows[0][0].empty())
        {
            auto first=grids_[4]->GetCellValue(0,0),second=grids_[4]->GetCellValue(0,1);
            grids_[4]->SetCellValue(0,0,wxS("missing"));if(check(message))return false;
            grids_[4]->SetCellValue(0,0,second);if(check(message))return false;
            grids_[4]->SetCellValue(0,1,first);return check(message) && capture(value);
        }
        grids_[4]->SetCellValue(0,0,wxS("missing"));if(check(message))return false;grids_[4]->SetCellValue(0,0,wxEmptyString);
        append(0,vector<string>(11));if(check(message))return false;grids_[0]->DeleteRows(grids_[0]->GetNumberRows()-1);
        grids_[0]->SetCellValue(0,7,wxS("[\"release\"]"));if(check(message))return false;grids_[0]->SetCellValue(0,7,wxEmptyString);
        grids_[0]->SetCellValue(0,9,wxS("5"));grids_[0]->SetCellValue(1,9,wxS("7"));
        grids_[1]->SetCellValue(0,4,wxS("missing"));if(check(message))return false;grids_[1]->SetCellValue(0,4,wxEmptyString);grids_[1]->SetCellValue(0,1,wxS("id:sector0"));grids_[1]->SetCellValue(0,3,wxS("20"));
        grids_[2]->SetCellValue(0,6,wxS("30"));
        if(!check(message)){global::error=message.utf8_string();return false;}return capture(value);
    }

private:
    wxString source_;EncounterState state_;AudioChoices choices_;wxNotebook* tabs_=nullptr;vector<wxGrid*> grids_;
    void choice(wxGrid* grid,int row,int col,const wxArrayString& values,bool blank=false)
    {
        auto options=values;if(blank && options.Index(wxEmptyString)==wxNOT_FOUND)options.Insert(wxEmptyString,0);
        grid->SetCellEditor(row,col,new wxGridCellChoiceEditor(options,true));
    }
    void append(unsigned index,const vector<string>& row)
    {
        const auto& table=state_.tables[index];auto* grid=grids_[index];if(unsigned(grid->GetNumberRows())>=table.limit || row.size()!=table.columns)return;
        int r=grid->GetNumberRows();grid->AppendRows();for(unsigned c=0;c<row.size();++c)grid->SetCellValue(r,c,wxString::FromUTF8(row[c]));
        if(table.name=="events"){grid->SetCellValue(r,0,wxString::Format(wxS("%d"),r));grid->SetReadOnly(r,0);}
        else if(table.name=="placements"){for(unsigned c=0;c<table.columns;++c)grid->SetReadOnly(r,c);}
        else if(table.name=="boss"){choice(grid,r,0,choices_["groups"],true);choice(grid,r,1,choices_["groups"],true);}
        else{
            unsigned start=table.name=="actors"?4:1;
            if(table.name=="actors")for(unsigned c=0;c<4;++c)grid->SetReadOnly(r,c);
            auto sectors=choices_["sectors"];sectors.Add(wxS("index:65535"));choice(grid,r,start,sectors,true);choice(grid,r,start+3,choices_["switches"],true);choice(grid,r,start+4,choices_["events"],true);
        }
    }

};
void editEncounters(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();
    if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered map definition."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-encounter-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-encounter-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("encounter-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    EncounterState state;AudioChoices choices;if(!readEncounterModel(files.model,state,choices)){report(window,wxS("Invalid encounter snapshot."),true);return;}
    EncounterEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeEncounterRequest(files.state,state)){report(window,wxS("Unable to write encounter changes."),true);return;}
    if(project(window,true)!=root)return;operate(window,root,{wxS("encounter-editor-save"),root,wxS("--source"),files.state});
}
bool encounterEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_ENCOUNTER_TEST_PROJECT"),&folder))return true;
    if(!wxGetEnv(wxS("SSA_ENCOUNTER_TEST_ARCHIVE"),&packed))return false;
    for(const auto& source:{folder,packed})for(const auto* path:{"definitions/map/first.map.json"})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/encounter-model-")),request=directory+wxS("/encounter-state.bin");wxString message;
        auto fail=[&](const char* step){wxFile f(directory+wxS("/encounter-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+source+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("encounter-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open");
        EncounterState state;AudioChoices choices;if(!readEncounterModel(model,state,choices))return fail("model");
        EncounterEditorDialog dialog(maineditor::window(),source,state,choices);if(!dialog.exercise() || !dialog.capture(state) || !writeEncounterRequest(request,state))return fail("controls");
        auto expected=state.tables;
        if(!run({wxS("encounter-editor-save"),source,wxS("--source"),request},message))return fail("save");
        if(!openProjectPath(source))return fail("open project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !manager()->closeArchive(archive))return fail("reopen archive");
        if(run({wxS("encounter-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/encounter-reopened-"));
        if(!run({wxS("encounter-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readEncounterModel(model,state,choices))return fail("reopen model");
        for(unsigned i=0;i<expected.size();++i)if(expected[i].rows!=state.tables[i].rows)return fail("saved values");
    }
    wxFile report_file(directory+wxS("/encounter-editor-result.txt"),wxFile::write);
    return report_file.IsOpened() && report_file.Write(wxS("PASS: event/group/legacy actor grids, read-only assignments, invalid rows/cycles/switches, stable activation sector, folder/GRO save/reopen and stale rejection\n"));
}
}
