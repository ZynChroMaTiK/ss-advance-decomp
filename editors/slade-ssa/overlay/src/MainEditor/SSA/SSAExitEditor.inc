namespace
{
struct ExitTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct ExitState
{
    vector<uint8_t> prefix;string kind;vector<ExitTable> tables;
    static vector<ExitTable> layout(const string& kind)
    {
        if(kind=="exit")return {{"fields",2,5,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSAXED01",8))return false;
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
bool readExitModel(const wxString& path,ExitState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"sectors","maps"}){auto* entry=archive.entryAtPath(string(name)+".txt");if(!entry || entry->size()>4*1024*1024)return false;choices[name]=wxSplit(wxString::FromUTF8(entry->data().asString()),'\n');}return true;
}
bool writeExitRequest(const wxString& path,const ExitState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class ExitEditorDialog final : public wxDialog
{
public:
    ExitEditorDialog(wxWindow* parent,const wxString& source,const ExitState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Map exit binding"),wxDefaultPosition,wxSize(920,520),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state)
    {
        SetMinSize(wxSize(820,400));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Bind one named exit to a sector and destination. The sector marker and map definition save together.\n"
            "Use a stable id: sector reference. The exit cannot contain the player start. Geometry and placements stay unchanged.\n"
            "Existing campaigns require their next map, or end on the final map. Change their order in Campaign and Story Panels.\n"
            "Mode sector exits on entering the sector; ankh exits on collecting the single original Ankh pickup. The marker is still required.\n"
            "Disable removes the binding only for maps outside campaigns. Shared map sources must be duplicated before marker edits.")),0,wxALL|wxEXPAND,10);
        grid_=new wxGrid(this,wxID_ANY);grid_->CreateGrid(int(state.tables[0].rows.size()),2);grid_->SetColLabelValue(0,wxS("Property"));grid_->SetColLabelValue(1,wxS("Value"));grid_->SetColSize(0,180);grid_->SetColSize(1,660);
        for(unsigned r=0;r<state.tables[0].rows.size();++r){auto row=state.tables[0].rows[r];grid_->SetCellValue(r,0,wxString::FromUTF8(row[0]));grid_->SetReadOnly(r,0);grid_->SetCellValue(r,1,wxString::FromUTF8(row[1]));
            if(row[0]=="enabled")grid_->SetCellEditor(r,1,new wxGridCellChoiceEditor({wxS("true"),wxS("false")},false));
            else if(row[0]=="mode")grid_->SetCellEditor(r,1,new wxGridCellChoiceEditor({wxS("sector"),wxS("ankh")},false));
            else if(row[0]=="sector" || row[0]=="target")grid_->SetCellEditor(r,1,new wxGridCellChoiceEditor(choices.at(row[0]=="sector"?"sectors":"maps"),true));}
        root->Add(grid_,1,wxALL|wxEXPAND,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate exit"));bottom->Add(validate);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(ExitState& out)
    {
        grid_->SaveEditControlValue();out=state_;auto& rows=out.tables[0].rows;if(grid_->GetNumberRows()!=int(rows.size()))return false;
        for(unsigned r=0;r<rows.size();++r)for(int c=0;c<2;++c){auto value=grid_->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos || (!c && value!=rows[r][c]))return false;rows[r][c]=value;}return out.write().size()<=65536;
    }
    bool check(wxString& message)
    {
        ExitState current;if(!capture(current)){message=wxS("Invalid exit settings table.");return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-exit-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writeExitRequest(request.path,current))return false;wxWindowDisabler guard;return run({wxS("exit-editor-check"),source_,wxS("--source"),request.path},message);
    }
    bool exercise()
    {
        wxString message;grid_->SetCellValue(4,1,wxS("ankh"));if(check(message))return false;grid_->SetCellValue(4,1,wxS("sector"));
        grid_->SetCellValue(3,1,wxS("end"));if(check(message))return false;grid_->SetCellValue(3,1,wxS("campaign:map/second"));
        grid_->SetCellValue(2,1,wxS("id:sector0"));if(check(message))return false;grid_->SetCellValue(2,1,wxS("id:sector1"));
        grid_->SetCellValue(1,1,wxS("depart"));if(!check(message)){global::error=message.utf8_string();return false;}return true;
    }
private:
    wxString source_;ExitState state_;wxGrid* grid_=nullptr;
};
void editExit(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered map definition."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-exit-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-exit-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("exit-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    ExitState state;AudioChoices choices;if(!readExitModel(files.model,state,choices)){report(window,wxS("Invalid exit snapshot."),true);return;}ExitEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeExitRequest(files.state,state)){report(window,wxS("Unable to write exit settings."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("exit-editor-save"),root,wxS("--source"),files.state});
}
bool exitEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_EXIT_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_EXIT_TEST_ARCHIVE"),&packed))return false;
    for(const auto& source:{folder,packed}){
        auto model=wxFileName::CreateTempFileName(directory+wxS("/exit-model-")),request=directory+wxS("/exit-state.bin");wxString message;const char* path="definitions/map/first.map.json";
        auto fail=[&](const char* step){wxFile f(directory+wxS("/exit-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("exit-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open");
        ExitState state;AudioChoices choices;if(!readExitModel(model,state,choices))return fail("model");ExitEditorDialog dialog(maineditor::window(),source,state,choices);
        if(!dialog.exercise() || !dialog.capture(state) || !writeExitRequest(request,state))return fail("controls");auto expected=state.tables;
        if(!run({wxS("exit-editor-save"),source,wxS("--source"),request},message))return fail("save");
        if(!openProjectPath(source))return fail("reopen");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !archive->entryAtPath("maps/first.udmf") || !manager()->closeArchive(archive))return fail("reopen entries");
        if(run({wxS("exit-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/exit-reopened-"));
        if(!run({wxS("exit-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readExitModel(model,state,choices))return fail("reopen model");
        if(expected[0].rows!=state.tables[0].rows)return fail("saved values");
    }
    wxFile result(directory+wxS("/exit-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: single-exit controls, start/route rejection, coupled marker/definition updates, folder/GRO save/reopen and stale rejection\n"));
}
}
