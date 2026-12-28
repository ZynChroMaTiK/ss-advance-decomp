namespace
{
struct DeclarationTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct DeclarationState
{
    vector<uint8_t> prefix;string kind;vector<DeclarationTable> tables;
    static vector<DeclarationTable> layout(const string& kind)
    {
        if(kind=="declarations")return {{"dependencies",2,16,{}},{"capabilities",1,21,{}},{"overrides",2,4096,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>1048576 || memcmp(data.data(),"SSAGRD01",8))return false;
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
bool readDeclarationModel(const wxString& path,DeclarationState& state)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;
    return true;
}
bool writeDeclarationRequest(const wxString& path,const DeclarationState& state)
{
    auto bytes=state.write();if(bytes.size()>1048576)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class DeclarationEditorDialog final : public wxDialog
{
public:
    DeclarationEditorDialog(wxWindow* parent,const wxString& source,const DeclarationState& state,const wxArrayString& caps,const wxArrayString& owned):
        wxDialog(parent,wxID_ANY,wxS("Package dependencies and overrides"),wxDefaultPosition,wxSize(1020,720),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state),caps_(caps),owned_(owned)
    {
        SetMinSize(wxSize(850,600));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Edit exact package dependencies, required capabilities and declared custom-asset replacements.\n"
            "Local validation checks declarations and owned replacements. It does not load other packages.\n"
            "After saving, use Edit Build Profile > Validate profile for availability, cycles, external target types,\n"
            "conflicting winners and full campaign admission. Assets and package ID/title/release stay intact.")),0,wxALL|wxEXPAND,10);
        auto* tabs=new wxNotebook(this,wxID_ANY);
        for(unsigned t=0;t<state.tables.size();++t){const auto& table=state.tables[t];auto* panel=new wxPanel(tabs);auto* box=new wxBoxSizer(wxVERTICAL);
            auto* grid=new wxGrid(panel,wxID_ANY);grid->CreateGrid(int(table.rows.size()),int(table.columns));grids_.push_back(grid);
            for(unsigned c=0;c<table.columns;++c){grid->SetColSize(c,table.columns==1?900:440);grid->SetColLabelValue(c,t==0?(c?wxS("Exact release (major.minor.patch)"):wxS("Package ID")):t==1?wxS("Required capability"):(c?wxS("Owned replacement asset"):wxS("Custom target asset")));}
            for(unsigned r=0;r<table.rows.size();++r)for(unsigned c=0;c<table.columns;++c)grid->SetCellValue(r,c,wxString::FromUTF8(table.rows[r][c]));box->Add(grid,1,wxALL|wxEXPAND,10);
            auto* buttons=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(panel,wxID_ANY,wxS("Add row"));auto* remove=new wxButton(panel,wxID_ANY,wxS("Remove row"));buttons->Add(add,0,wxRIGHT,5);buttons->Add(remove);box->Add(buttons,0,wxALL,10);
            add->Bind(wxEVT_BUTTON,[this,t](wxCommandEvent&){auto* g=grids_[t];if(unsigned(g->GetNumberRows())<state_.tables[t].limit){g->AppendRows();choices(t);}});
            remove->Bind(wxEVT_BUTTON,[grid](wxCommandEvent&){if(grid->GetGridCursorRow()>=0 && grid->GetGridCursorRow()<grid->GetNumberRows())grid->DeleteRows(grid->GetGridCursorRow());});
            panel->SetSizer(box);tabs->AddPage(panel,t==0?wxS("Dependencies"):t==1?wxS("Capabilities"):wxS("Overrides"));choices(t);
        }
        root->Add(tabs,1,wxALL|wxEXPAND,5);message_=new wxTextCtrl(this,wxID_ANY,wxS("Local checks do not certify a linked build. Save source changes, then validate the build profile."),wxDefaultPosition,wxSize(-1,100),wxTE_MULTILINE|wxTE_READONLY);root->Add(message_,0,wxALL|wxEXPAND,10);
        auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate local declarations"));bottom->Add(validate);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply declarations"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){check();});Bind(wxEVT_BUTTON,[this](wxCommandEvent&){if(check())EndModal(wxID_OK);},wxID_OK);
    }
    bool capture(DeclarationState& out)
    {
        out=state_;for(unsigned t=0;t<grids_.size();++t){auto* g=grids_[t];g->SaveEditControlValue();auto& table=out.tables[t];if(unsigned(g->GetNumberRows())>table.limit)return false;table.rows.clear();
            for(int r=0;r<g->GetNumberRows();++r){vector<string> row;for(unsigned c=0;c<table.columns;++c){auto value=g->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos)return false;row.push_back(value);}table.rows.push_back(row);}}
        return out.write().size()<=1048576;
    }
    bool check()
    {
        DeclarationState current;if(!capture(current)){message_->SetValue(wxS("Invalid declaration table bounds."));return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-declarations-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writeDeclarationRequest(request.path,current))return false;wxString text;bool ok;{wxWindowDisabler guard;ok=run({wxS("declaration-editor-check"),source_,wxS("--source"),request.path},text);}message_->SetValue(text);return ok;
    }
    bool exercise()
    {
        auto* deps=grids_[0];auto* caps=grids_[1];auto* overrides=grids_[2];if(deps->GetNumberRows() || caps->GetNumberRows() || overrides->GetNumberRows())return false;
        deps->AppendRows();deps->SetCellValue(0,0,wxS("campaign"));deps->SetCellValue(0,1,wxS("01.0.0"));if(check())return false;deps->SetCellValue(0,1,wxS("0.1.0"));
        caps->AppendRows();caps->SetCellValue(0,0,wxS("general-scripting-v1"));if(check())return false;caps->SetCellValue(0,0,wxS("indexed-world-v1"));
        overrides->AppendRows();overrides->SetCellValue(0,0,wxS("campaign:material/wall"));overrides->SetCellValue(0,1,wxS("patch:material/absent"));if(check())return false;
        overrides->SetCellValue(0,1,wxS("patch:material/wall"));if(owned_.Index(wxS("patch:material/wall"))==wxNOT_FOUND || caps_.Index(wxS("indexed-world-v1"))==wxNOT_FOUND)return false;
        if(!check()){global::error=message_->GetValue().utf8_string();return false;}return true;
    }
private:
    void choices(unsigned t){for(int r=0;r<grids_[t]->GetNumberRows();++r){if(t==1)grids_[t]->SetCellEditor(r,0,new wxGridCellChoiceEditor(caps_,false));if(t==2)grids_[t]->SetCellEditor(r,1,new wxGridCellChoiceEditor(owned_,true));}}
    wxString source_;DeclarationState state_;wxArrayString caps_,owned_;vector<wxGrid*> grids_;wxTextCtrl* message_=nullptr;
};
bool declarationChoices(const wxString& path,wxArrayString& caps,wxArrayString& owned)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;
    auto read=[&](const char* name,wxArrayString& out){auto* e=archive.entryAtPath(name);if(!e || e->size()>4*1024*1024)return false;auto text=wxString::FromUTF8(reinterpret_cast<const char*>(e->data().data()),e->size());out.Clear();if(!text.empty())out=wxSplit(text,'\n');return out.size()<=4096;};
    return read("capabilities.txt",caps) && read("owned.txt",owned);
}
void editDeclarations(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-declarations-model-")),request=wxFileName::CreateTempFileName(wxS("ssa-declarations-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(request);}} files;
    wxString message;if(!run({wxS("declaration-editor-open"),root,wxS("--output"),files.model},message)){report(window,message,true);return;}
    DeclarationState state;wxArrayString caps,owned;if(!readDeclarationModel(files.model,state) || !declarationChoices(files.model,caps,owned)){report(window,wxS("Invalid declaration snapshot."),true);return;}
    DeclarationEditorDialog dialog(window,root,state,caps,owned);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeDeclarationRequest(files.request,state)){report(window,wxS("Unable to write declaration request."),true);return;}
    if(project(window,true)!=root)return;operate(window,root,{wxS("declaration-editor-save"),root,wxS("--source"),files.request});
}
bool declarationEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_DECLARATION_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_DECLARATION_TEST_ARCHIVE"),&packed))return false;
    auto fail=[&](const char* step,const wxString& message){wxFile f(directory+wxS("/declaration-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
    auto* menus=maineditor::window()->GetMenuBar();if(!menus || menus->FindMenuItem(wxS("SSA"),wxS("Package Dependencies and Overrides..."))==wxNOT_FOUND)return fail("menu",{});unsigned n=0;
    for(const auto& source:{folder,packed}){
        auto model=directory+wxString::Format(wxS("/declaration-model-%u.zip"),n++),request=directory+wxS("/declaration-state.bin");wxString message;
        if(!run({wxS("declaration-editor-open"),source,wxS("--output"),model},message))return fail("open",message);
        DeclarationState state;wxArrayString caps,owned;if(!readDeclarationModel(model,state) || !declarationChoices(model,caps,owned))return fail("model",message);
        DeclarationEditorDialog dialog(maineditor::window(),source,state,caps,owned);if(!dialog.exercise() || !dialog.capture(state) || !writeDeclarationRequest(request,state))return fail("controls",message);
        if(!run({wxS("declaration-editor-save"),source,wxS("--source"),request},message))return fail("save",message);
        if(run({wxS("declaration-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted",message);
        if(!openProjectPath(source))return fail("archive reopen",message);auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath("mod.json") || !manager()->closeArchive(archive))return fail("archive entries",message);
        model=directory+wxString::Format(wxS("/declaration-model-%u.zip"),n++);DeclarationState saved;
        if(!run({wxS("declaration-editor-open"),source,wxS("--output"),model},message) || !readDeclarationModel(model,saved))return fail("reopen",message);
        for(unsigned t=0;t<state.tables.size();++t)if(state.tables[t].rows!=saved.tables[t].rows)return fail("saved values",message);
    }
    wxFile result(directory+wxS("/declaration-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: folder/GRO declaration grids, choices, invalid version/capability/replacement rejection, save/reopen and stale rejection\n"));
}
}
