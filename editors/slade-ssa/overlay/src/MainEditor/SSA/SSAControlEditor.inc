namespace
{
struct ControlTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct ControlState
{
    vector<uint8_t> prefix;string kind;vector<ControlTable> tables;
    static vector<ControlTable> layout(const string& kind)
    {
        if(kind=="controls")return {{"movers",8,25,{}},{"switches",4,16,{}},{"teleports",4,16,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSACTL01",8))return false;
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
bool readControlModel(const wxString& path,ControlState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"sectors","lines","textures"})
    {
        auto* list=archive.entryAtPath(string(name)+".txt");if(!list || list->size()>4*1024*1024)return false;
        choices[name]=wxSplit(wxString::FromUTF8(list->data().asString()),'\n');
    }
    return true;
}
bool writeControlRequest(const wxString& path,const ControlState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);
    return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class ControlEditorDialog final : public wxDialog
{
public:
    ControlEditorDialog(wxWindow* parent,const wxString& source,const ControlState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Map movers, switches and teleports"),wxDefaultPosition,wxSize(1040,650),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),
        source_(source),state_(state),choices_(choices)
    {
        SetMinSize(wxSize(820,520));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Existing doors/lifts, use switches and sector teleports. Geometry is read-only.\n"
            "Choose id: references for stable sectors/walls; index: retains legacy numeric references.\n"
            "Mover row numbers stay fixed. Add at the end or remove the last row; referenced removals are rejected.\n"
            "Blank mover values keep compiler defaults. Switch targets are comma-separated mover row numbers.\n"
            "Validate compiles the map using its existing profile, clearance, control and dependency limits.")),0,wxALL|wxEXPAND,10);
        tabs_=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<state.tables.size();++i)
        {
            auto table=state.tables[i];auto* panel=new wxPanel(tabs_);auto* body=new wxBoxSizer(wxVERTICAL);
            auto* grid=new wxGrid(panel,wxID_ANY);grid->CreateGrid(0,table.columns);grids_.push_back(grid);
            vector<string> labels=table.name=="movers"?vector<string>{"Row","Sector","Kind","Lower","Upper","Speed","Wait ticks","Radius"}:table.name=="switches"?vector<string>{"ID","Wall line","On texture","Mover rows"}:vector<string>{"Source sector","Destination X","Destination Y","Angle"};
            for(unsigned c=0;c<table.columns;++c){grid->SetColLabelValue(c,wxString::FromUTF8(labels[c]));grid->SetColSize(c,table.name=="movers"?(c==0?55:c==1?220:95):220);}
            body->Add(grid,1,wxEXPAND|wxALL,6);
            for(auto row:table.rows)append(i,row);
            if(table.name!="fields")
            {
                auto* row=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(panel,wxID_ANY,wxS("Add"));auto* remove=new wxButton(panel,wxID_ANY,wxS("Remove last"));
                row->Add(add,0,wxRIGHT,6);row->Add(remove);body->Add(row,0,wxALL,6);
                add->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){append(i,vector<string>(state_.tables[i].columns));});
                remove->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){auto* grid=grids_[i];int r=grid->GetNumberRows()-1;if(r>=0 && r<grid->GetNumberRows())grid->DeleteRows(r);});
            }
            panel->SetSizer(body);wxString label=table.name=="movers"?wxS("Doors and lifts"):table.name=="switches"?wxS("Use switches"):wxS("Teleports");
            tabs_->AddPage(panel,label);
        }
        root->Add(tabs_,1,wxEXPAND|wxLEFT|wxRIGHT,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);
        auto* validate=new wxButton(this,wxID_ANY,wxS("Validate map controls"));bottom->Add(validate,0,wxRIGHT,10);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));
        FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(ControlState& out)
    {
        out=state_;
        for(unsigned i=0;i<grids_.size();++i)
        {
            auto* grid=grids_[i];grid->SaveEditControlValue();auto& table=out.tables[i];table.rows.clear();
            if(unsigned(grid->GetNumberRows())>table.limit || (table.name=="fields" && unsigned(grid->GetNumberRows())!=state_.tables[i].rows.size()))return false;
            for(int r=0;r<grid->GetNumberRows();++r)
            {
                vector<string> row;for(unsigned c=0;c<table.columns;++c){auto value=grid->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos)return false;row.push_back(value);}
                if(table.name=="fields" && row[0]!=state_.tables[i].rows[r][0])return false;table.rows.push_back(row);
            }
        }
        return out.write().size()<=65536;
    }
    bool check(wxString& message)
    {
        ControlState current;if(!capture(current)){message=wxS("Invalid control table size or row identity.");return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-control-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writeControlRequest(request.path,current)){message=wxS("Unable to write map controls.");return false;}
        wxWindowDisabler guard;return run({wxS("control-editor-check"),source_,wxS("--source"),request.path},message);
    }
    bool exercise()
    {
        wxString message;ControlState value;if(!capture(value))return false;
        append(0,vector<string>(8));if(check(message))return false;grids_[0]->DeleteRows(grids_[0]->GetNumberRows()-1);
        grids_[0]->SetCellValue(0,1,wxS("id:sector1"));grids_[0]->SetCellValue(0,5,wxS("5"));if(check(message))return false;grids_[0]->SetCellValue(0,5,wxS("4"));grids_[0]->SetCellValue(0,6,wxS("90"));grids_[0]->SetCellValue(0,7,wxS("256"));
        grids_[1]->SetCellValue(0,1,wxS("id:line2"));grids_[1]->SetCellValue(0,3,wxS("9"));if(check(message))return false;grids_[1]->SetCellValue(0,3,wxS("0"));
        grids_[2]->SetCellValue(0,0,wxS("id:sector2"));grids_[2]->SetCellValue(0,1,wxS("384"));if(check(message))return false;grids_[2]->SetCellValue(0,1,wxS("160"));grids_[2]->SetCellValue(0,3,wxS("180"));
        if(!check(message)){global::error=message.utf8_string();return false;}return capture(value);
    }

private:
    wxString source_;ControlState state_;AudioChoices choices_;wxNotebook* tabs_=nullptr;vector<wxGrid*> grids_;
    void choice(wxGrid* grid,int row,int col,const wxArrayString& values,bool blank=false)
    {
        auto options=values;if(blank && options.Index(wxEmptyString)==wxNOT_FOUND)options.Insert(wxEmptyString,0);
        grid->SetCellEditor(row,col,new wxGridCellChoiceEditor(options,true));
    }
    void append(unsigned index,const vector<string>& row)
    {
        const auto& table=state_.tables[index];auto* grid=grids_[index];if(unsigned(grid->GetNumberRows())>=table.limit || row.size()!=table.columns)return;
        int r=grid->GetNumberRows();grid->AppendRows();for(unsigned c=0;c<row.size();++c)grid->SetCellValue(r,c,wxString::FromUTF8(row[c]));
        if(table.name=="movers")
        {
            grid->SetCellValue(r,0,wxString::Format(wxS("%d"),r));grid->SetReadOnly(r,0);choice(grid,r,1,choices_["sectors"]);choice(grid,r,2,{wxS("door"),wxS("lift")});
        }
        else if(table.name=="switches"){choice(grid,r,1,choices_["lines"]);choice(grid,r,2,choices_["textures"]);}
        else choice(grid,r,0,choices_["sectors"]);
    }

};
void editControls(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();
    if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered map definition."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-control-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-control-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("control-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    ControlState state;AudioChoices choices;if(!readControlModel(files.model,state,choices)){report(window,wxS("Invalid map control snapshot."),true);return;}
    ControlEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeControlRequest(files.state,state)){report(window,wxS("Unable to write map control changes."),true);return;}
    if(project(window,true)!=root)return;operate(window,root,{wxS("control-editor-save"),root,wxS("--source"),files.state});
}
bool controlEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_CONTROL_TEST_PROJECT"),&folder))return true;
    if(!wxGetEnv(wxS("SSA_CONTROL_TEST_ARCHIVE"),&packed))return false;
    for(const auto& source:{folder,packed})for(const auto* path:{"definitions/map/first.map.json"})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/control-model-")),request=directory+wxS("/control-state.bin");wxString message;
        auto fail=[&](const char* step){wxFile f(directory+wxS("/control-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+source+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("control-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open");
        ControlState state;AudioChoices choices;if(!readControlModel(model,state,choices))return fail("model");
        ControlEditorDialog dialog(maineditor::window(),source,state,choices);if(!dialog.exercise() || !dialog.capture(state) || !writeControlRequest(request,state))return fail("controls");
        auto expected=state.tables;
        if(!run({wxS("control-editor-save"),source,wxS("--source"),request},message))return fail("save");
        if(!openProjectPath(source))return fail("open project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !manager()->closeArchive(archive))return fail("reopen archive");
        if(run({wxS("control-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/control-reopened-"));
        if(!run({wxS("control-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readControlModel(model,state,choices))return fail("reopen model");
        for(unsigned i=0;i<expected.size();++i)if(expected[i].rows!=state.tables[i].rows)return fail("saved values");
    }
    wxFile report_file(directory+wxS("/control-editor-result.txt"),wxFile::write);
    return report_file.IsOpened() && report_file.Write(wxS("PASS: mover/switch/teleport grids and choices, invalid rows/speed/target/destination rejection, stable references, folder/GRO save/reopen and stale rejection\n"));
}
}
