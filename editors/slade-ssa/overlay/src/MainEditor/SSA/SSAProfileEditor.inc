namespace
{
struct ProfileTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct ProfileState
{
    vector<uint8_t> prefix;string kind;vector<ProfileTable> tables;
    static vector<ProfileTable> layout(const string& kind)
    {
        if(kind=="profile")return {{"fields",2,1,{}},{"packages",1,16,{}},{"winners",2,4096,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<88 || data.size()>1048576 || memcmp(data.data(),"SSAPRF01",8))return false;
        size_t at=72;bool ok=true;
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
bool readProfileModel(const wxString& path,ProfileState& state)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;
    return true;
}
bool writeProfileRequest(const wxString& path,const ProfileState& state)
{
    auto bytes=state.write();if(bytes.size()>1048576)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class ProfileEditorDialog final : public wxDialog
{
public:
    ProfileEditorDialog(wxWindow* parent,const wxString& source,const ProfileState& state):
        wxDialog(parent,wxID_ANY,wxS("Build profile"),wxDefaultPosition,wxSize(1040,800),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state)
    {
        SetMinSize(wxSize(850,640));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Select saved source folders or GRO packages. Relative paths use the profile's directory.\n"
            "Dependencies determine link order; conflicting overrides require an explicit winner below.\n"
            "Scan lists declarations. Validate compiles the linked campaign. Save writes only this profile.\n"
            "Package declarations are read-only here. Save source edits in other windows before validating.")),0,wxALL|wxEXPAND,10);
        root->Add(new wxStaticText(this,wxID_ANY,source),0,wxLEFT|wxRIGHT|wxEXPAND,10);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Campaign")),0,wxLEFT|wxTOP,10);
        campaign_=new wxComboBox(this,wxID_ANY,wxEmptyString);if(!state.tables[0].rows.empty())campaign_->SetValue(wxString::FromUTF8(state.tables[0].rows[0][1]));root->Add(campaign_,0,wxALL|wxEXPAND,10);
        packages_=makeGrid(state.tables[1],{wxS("Source package path (1..16)")});root->Add(packages_,1,wxLEFT|wxRIGHT|wxEXPAND,10);
        auto* buttons=new wxBoxSizer(wxHORIZONTAL);
        auto button=[&](const wxString& label,auto fn){auto* b=new wxButton(this,wxID_ANY,label);buttons->Add(b,0,wxRIGHT,5);b->Bind(wxEVT_BUTTON,fn);};
        button(wxS("Add folder..."),[this](wxCommandEvent&){wxDirDialog d(this,wxS("Choose saved source folder"));if(d.ShowModal()==wxID_OK)addPackage(d.GetPath());});
        button(wxS("Add GRO..."),[this](wxCommandEvent&){wxFileDialog d(this,wxS("Choose saved source package"),{},{},wxS("SSA source package (*.gro)|*.gro"),wxFD_OPEN|wxFD_FILE_MUST_EXIST);if(d.ShowModal()==wxID_OK)addPackage(d.GetPath());});
        button(wxS("Add path"),[this](wxCommandEvent&){addPackage(wxEmptyString);});
        button(wxS("Remove path"),[this](wxCommandEvent&){removeRow(packages_);});root->Add(buttons,0,wxALL,10);
        winners_=makeGrid(state.tables[2],{wxS("Overridden target"),wxS("Selected declared replacement")});root->Add(winners_,1,wxLEFT|wxRIGHT|wxEXPAND,10);
        auto* rows=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(this,wxID_ANY,wxS("Add winner"));auto* remove=new wxButton(this,wxID_ANY,wxS("Remove winner"));rows->Add(add,0,wxRIGHT,5);rows->Add(remove);
        add->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){if(winners_->GetNumberRows()<4096){winners_->AppendRows();choices();}});
        remove->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){removeRow(winners_);});root->Add(rows,0,wxALL,10);
        report_=new wxTextCtrl(this,wxID_ANY,wxS("Scan packages to list dependencies and available campaigns/overrides."),wxDefaultPosition,wxSize(-1,140),wxTE_MULTILINE|wxTE_READONLY);root->Add(report_,1,wxLEFT|wxRIGHT|wxEXPAND,10);
        auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* scan=new wxButton(this,wxID_ANY,wxS("Scan packages"));auto* check=new wxButton(this,wxID_ANY,wxS("Validate profile"));bottom->Add(scan,0,wxRIGHT,5);bottom->Add(check);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Save profile"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        scan->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){validate(false);});check->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){validate(true);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){if(validate(true))EndModal(wxID_OK);},wxID_OK);
    }
    bool capture(ProfileState& out)
    {
        out=state_;auto campaign=campaign_->GetValue().utf8_string();if(campaign.size()>1024)return false;out.tables[0].rows={{"campaign",campaign}};
        unsigned index=1;for(auto* grid:{packages_,winners_}){grid->SaveEditControlValue();auto& table=out.tables[index++];table.rows.clear();if(unsigned(grid->GetNumberRows())>table.limit)return false;
            for(int r=0;r<grid->GetNumberRows();++r){vector<string> row;for(unsigned c=0;c<table.columns;++c){auto value=grid->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos)return false;row.push_back(value);}table.rows.push_back(row);}}
        return out.write().size()<=1048576;
    }
    bool validate(bool compile)
    {
        ProfileState current;if(!capture(current)){report_->SetValue(wxS("Invalid profile table bounds."));return false;}
        struct Files{wxString request=wxFileName::CreateTempFileName(wxS("ssa-profile-request-")),model=wxFileName::CreateTempFileName(wxS("ssa-profile-review-"));~Files(){wxRemoveFile(request);wxRemoveFile(model);}} files;
        if(!writeProfileRequest(files.request,current))return false;wxString message;bool ok;
        {wxWindowDisabler guard;ok=run({compile?wxS("profile-editor-check"):wxS("profile-editor-scan"),source_,wxS("--source"),files.request,wxS("--output"),files.model},message);}
        report_->SetValue(message);if(!ok)return false;
        ProfileState reviewed;if(!readProfileModel(files.model,reviewed))return false;
        ZipArchive archive;if(!archive.open(files.model.utf8_string()))return false;
        auto read=[&](const char* name,wxArrayString& output){auto* entry=archive.entryAtPath(name);if(!entry || entry->size()>4*1024*1024)return false;auto text=wxString::FromUTF8(reinterpret_cast<const char*>(entry->data().data()),entry->size());output.Clear();if(!text.empty())output=wxSplit(text,'\n');return output.size()<=4096;};
        wxArrayString campaigns;if(!read("campaigns.txt",campaigns) || !read("targets.txt",targets_) || !read("winners.txt",replacements_))return false;
        auto selected=campaign_->GetValue();campaign_->Clear();campaign_->Append(campaigns);campaign_->SetValue(selected);state_=reviewed;choices();return true;
    }
    bool exercise(bool fresh)
    {
        if(fresh){addPackage(wxS("patch"));addPackage(wxS("other"));addPackage(wxS("campaign"));}
        if(!validate(false) || campaign_->FindString(wxS("campaign:campaign/main"))==wxNOT_FOUND || targets_.empty() || replacements_.size()!=2)return false;
        campaign_->SetValue(wxS("campaign:campaign/main"));if(validate(true))return false;
        winners_->AppendRows();winners_->SetCellValue(0,0,wxS("campaign:material/wall"));winners_->SetCellValue(0,1,wxS("patch:material/absent"));if(validate(true))return false;
        winners_->SetCellValue(0,1,wxS("patch:material/wall"));if(!validate(true)){global::error=report_->GetValue().utf8_string();return false;}return true;
    }
private:
    wxGrid* makeGrid(const ProfileTable& table,const wxArrayString& labels)
    {
        auto* grid=new wxGrid(this,wxID_ANY);grid->CreateGrid(int(table.rows.size()),int(table.columns));for(unsigned c=0;c<table.columns;++c){grid->SetColLabelValue(c,labels[c]);grid->SetColSize(c,table.columns==1?940:460);}
        for(unsigned r=0;r<table.rows.size();++r)for(unsigned c=0;c<table.columns;++c)grid->SetCellValue(r,c,wxString::FromUTF8(table.rows[r][c]));return grid;
    }
    void addPackage(const wxString& path){if(packages_->GetNumberRows()<16){packages_->AppendRows();packages_->SetCellValue(packages_->GetNumberRows()-1,0,path);}}
    void removeRow(wxGrid* grid){if(grid->GetGridCursorRow()>=0 && grid->GetGridCursorRow()<grid->GetNumberRows())grid->DeleteRows(grid->GetGridCursorRow());}
    void choices(){for(int r=0;r<winners_->GetNumberRows();++r){winners_->SetCellEditor(r,0,new wxGridCellChoiceEditor(targets_,true));winners_->SetCellEditor(r,1,new wxGridCellChoiceEditor(replacements_,true));}}
    wxString source_;ProfileState state_;wxComboBox* campaign_=nullptr;wxGrid* packages_=nullptr;wxGrid* winners_=nullptr;wxTextCtrl* report_=nullptr;wxArrayString targets_,replacements_;
};
void editProfile(wxWindow* window,bool create)
{
    wxFileDialog choose(window,create?wxS("Create an SSA build profile outside source packages"):wxS("Edit an SSA build profile"),{},create?wxS("campaign.profile.json"):wxEmptyString,
        wxS("SSA build profile (*.json)|*.json"),create?wxFD_SAVE:wxFD_OPEN|wxFD_FILE_MUST_EXIST);
    if(choose.ShowModal()!=wxID_OK)return;auto source=choose.GetPath();if(create && wxFileExists(source)){report(window,wxS("Choose a new filename. Use Edit Build Profile for an existing profile."),true);return;}
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-profile-model-")),request=wxFileName::CreateTempFileName(wxS("ssa-profile-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(request);}} files;
    wxString message;if(!run({wxS("profile-editor-open"),source,wxS("--output"),files.model},message)){report(window,message,true);return;}
    ProfileState state;if(!readProfileModel(files.model,state)){report(window,wxS("Invalid profile snapshot."),true);return;}ProfileEditorDialog dialog(window,source,state);
    if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state) || !writeProfileRequest(files.request,state))return;
    bool ok;{wxWindowDisabler guard;ok=run({wxS("profile-editor-save"),source,wxS("--source"),files.request},message);}report(window,message,!ok);
}
bool profileEditorIntegration(const wxString& directory)
{
    wxString profile;if(!wxGetEnv(wxS("SSA_PROFILE_TEST_PROFILE"),&profile))return true;
    auto fail=[&](const char* step,const wxString& message){wxFile f(directory+wxS("/profile-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
    auto* menus=maineditor::window()->GetMenuBar();if(!menus || menus->FindMenuItem(wxS("SSA"),wxS("New Build Profile..."))==wxNOT_FOUND || menus->FindMenuItem(wxS("SSA"),wxS("Edit Build Profile..."))==wxNOT_FOUND)return fail("menus",{});
    auto fresh=wxFileName(profile).GetPath()+wxS("/new.profile.json");unsigned n=0;
    for(const auto& source:{profile,fresh}){
        auto model=directory+wxString::Format(wxS("/profile-model-%u.zip"),n++),request=directory+wxS("/profile-state.bin");wxString message;
        if(!run({wxS("profile-editor-open"),source,wxS("--output"),model},message))return fail("open",message);
        ProfileState state;if(!readProfileModel(model,state))return fail("model",message);ProfileEditorDialog dialog(maineditor::window(),source,state);
        if(!dialog.exercise(source==fresh) || !dialog.capture(state) || !writeProfileRequest(request,state))return fail("controls",message);
        if(!run({wxS("profile-editor-save"),source,wxS("--source"),request},message))return fail("save",message);
        if(run({wxS("profile-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted",message);
        model=directory+wxString::Format(wxS("/profile-model-%u.zip"),n++);
        ProfileState saved;if(!run({wxS("profile-editor-open"),source,wxS("--output"),model},message) || !readProfileModel(model,saved))return fail("reopen",message);
        for(unsigned t=0;t<state.tables.size();++t)if(saved.tables[t].rows!=state.tables[t].rows)return fail("saved values",message);
    }
    wxFile result(directory+wxS("/profile-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: new/existing profile controls, package scan, campaign choices, conflict/invalid winner rejection, validated save/reopen and stale rejection\n"));
}
}
