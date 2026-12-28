namespace
{
struct PackageTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct PackageState
{
    vector<uint8_t> prefix;string kind;vector<PackageTable> tables;
    static vector<PackageTable> layout(const string& kind)
    {
        if(kind=="package")return {{"fields",2,3,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSAPED01",8))return false;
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
bool readPackageModel(const wxString& path,PackageState& state)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;
    return true;
}
bool writePackageRequest(const wxString& path,const PackageState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class PackageEditorDialog final : public wxDialog
{
public:
    PackageEditorDialog(wxWindow* parent,const wxString& source,const PackageState& state):
        wxDialog(parent,wxID_ANY,wxS("Package settings"),wxDefaultPosition,wxSize(920,520),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state)
    {
        SetMinSize(wxSize(820,400));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Set the mod browser title and exact release version. The package ID is read-only.\n"
            "Title: 1..127 printable ASCII characters. Release: major.minor.patch, each part 0..999999, no leading zeros.\n"
            "Assets, dependencies and replacement bindings stay intact. Compile/export still checks all content.\n"
            "Changing metadata changes exported identity; previous map-entry checkpoints are not migrated.")),0,wxALL|wxEXPAND,10);
        grid_=new wxGrid(this,wxID_ANY);grid_->CreateGrid(int(state.tables[0].rows.size()),2);grid_->SetColLabelValue(0,wxS("Property"));grid_->SetColLabelValue(1,wxS("Value"));grid_->SetColSize(0,180);grid_->SetColSize(1,660);
        for(unsigned r=0;r<state.tables[0].rows.size();++r){auto row=state.tables[0].rows[r];grid_->SetCellValue(r,0,wxString::FromUTF8(row[0]));grid_->SetReadOnly(r,0);grid_->SetCellValue(r,1,wxString::FromUTF8(row[1]));
            if(row[0]=="id")grid_->SetReadOnly(r,1);}
        root->Add(grid_,1,wxALL|wxEXPAND,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate settings"));bottom->Add(validate);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(PackageState& out)
    {
        grid_->SaveEditControlValue();out=state_;auto& rows=out.tables[0].rows;if(grid_->GetNumberRows()!=int(rows.size()))return false;
        for(unsigned r=0;r<rows.size();++r)for(int c=0;c<2;++c){auto value=grid_->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos || (!c && value!=rows[r][c]))return false;rows[r][c]=value;}return out.write().size()<=65536;
    }
    bool check(wxString& message)
    {
        PackageState current;if(!capture(current)){message=wxS("Invalid package settings table.");return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-package-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writePackageRequest(request.path,current))return false;wxWindowDisabler guard;return run({wxS("package-editor-check"),source_,wxS("--source"),request.path},message);
    }
    bool exercise()
    {
        wxString message;if(!grid_->IsReadOnly(0,1))return false;
        grid_->SetCellValue(1,1,wxEmptyString);if(check(message))return false;
        grid_->SetCellValue(1,1,wxS("Edited package"));grid_->SetCellValue(2,1,wxS("02.3.4"));if(check(message))return false;
        grid_->SetCellValue(2,1,wxS("2.3.4"));if(!check(message)){global::error=message.utf8_string();return false;}return true;
    }

private:
    wxString source_;PackageState state_;wxGrid* grid_=nullptr;
};
void editPackage(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-package-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-package-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("package-editor-open"),root,wxS("--output"),files.model},message)){report(window,message,true);return;}
    PackageState state;if(!readPackageModel(files.model,state)){report(window,wxS("Invalid package snapshot."),true);return;}PackageEditorDialog dialog(window,root,state);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writePackageRequest(files.state,state)){report(window,wxS("Unable to write package settings."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("package-editor-save"),root,wxS("--source"),files.state});
}
bool packageEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_PACKAGE_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_PACKAGE_TEST_ARCHIVE"),&packed))return false;
    auto* menus=maineditor::window()->GetMenuBar();
    if(!menus || menus->FindMenuItem(wxS("SSA"),wxS("Package Settings..."))==wxNOT_FOUND ||
       menus->FindMenuItem(wxS("SSA"),wxS("Choose Map Texture Resources..."))==wxNOT_FOUND ||
       menus->FindMenuItem(wxS("SSA"),wxS("Select Texture Family..."))!=wxNOT_FOUND)return false;
    for(const auto& source:{folder,packed}){
        auto model=wxFileName::CreateTempFileName(directory+wxS("/package-model-")),request=directory+wxS("/package-state.bin");wxString message;const char* path="mod.json";
        auto fail=[&](const char* step){wxFile f(directory+wxS("/package-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("package-editor-open"),source,wxS("--output"),model},message))return fail("open");
        PackageState state;if(!readPackageModel(model,state))return fail("model");PackageEditorDialog dialog(maineditor::window(),source,state);
        if(!dialog.exercise() || !dialog.capture(state) || !writePackageRequest(request,state))return fail("controls");auto expected=state.tables;
        if(!run({wxS("package-editor-save"),source,wxS("--source"),request},message))return fail("save");
        if(!openProjectPath(source))return fail("reopen");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !archive->entryAtPath("maps/first.udmf") || !manager()->closeArchive(archive))return fail("reopen entries");
        if(run({wxS("package-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/package-reopened-"));
        if(!run({wxS("package-editor-open"),source,wxS("--output"),model},message) || !readPackageModel(model,state))return fail("reopen model");
        if(expected[0].rows!=state.tables[0].rows)return fail("saved values");
    }
    wxFile result(directory+wxS("/package-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: package title/release controls, read-only ID, invalid metadata rejection, folder/GRO save/reopen and stale rejection\n"));
}
}
