namespace
{
struct ArenaTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct ArenaState
{
    vector<uint8_t> prefix;string kind;vector<ArenaTable> tables;
    static vector<ArenaTable> layout(const string& kind)
    {
        if(kind=="arena")return {{"fields",2,4,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSAARE01",8))return false;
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
bool readArenaModel(const wxString& path,ArenaState& state)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;
    return true;
}
bool writeArenaRequest(const wxString& path,const ArenaState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class ArenaEditorDialog final : public wxDialog
{
public:
    ArenaEditorDialog(wxWindow* parent,const wxString& source,const ArenaState& state):
        wxDialog(parent,wxID_ANY,wxS("Arena settings"),wxDefaultPosition,wxSize(920,520),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state)
    {
        SetMinSize(wxSize(820,400));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Player starts and item pads are counted from map placements and are read-only here.\n"
            "Item schedule: 0 = no pads; 12..15 = the original arena schedules. Pads require a schedule.\n"
            "Edit starts/pads in the map editor. Apply validates the complete arena without changing geometry.")),0,wxALL|wxEXPAND,10);
        grid_=new wxGrid(this,wxID_ANY);grid_->CreateGrid(int(state.tables[0].rows.size()),2);grid_->SetColLabelValue(0,wxS("Property"));grid_->SetColLabelValue(1,wxS("Value"));grid_->SetColSize(0,180);grid_->SetColSize(1,660);
        for(unsigned r=0;r<state.tables[0].rows.size();++r){auto row=state.tables[0].rows[r];grid_->SetCellValue(r,0,wxString::FromUTF8(row[0]));grid_->SetReadOnly(r,0);grid_->SetCellValue(r,1,wxString::FromUTF8(row[1]));
            if(r<3)grid_->SetReadOnly(r,1);else {wxArrayString choices;for(auto value:{"0","12","13","14","15"})choices.Add(wxString::FromUTF8(value));grid_->SetCellEditor(r,1,new wxGridCellChoiceEditor(choices,false));}}
        root->Add(grid_,1,wxALL|wxEXPAND,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate settings"));bottom->Add(validate);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(ArenaState& out)
    {
        grid_->SaveEditControlValue();out=state_;auto& rows=out.tables[0].rows;if(grid_->GetNumberRows()!=int(rows.size()))return false;
        for(unsigned r=0;r<rows.size();++r)for(int c=0;c<2;++c){auto value=grid_->GetCellValue(r,c).utf8_string();if(value.size()>1024 || value.find('\0')!=string::npos || (!c && value!=rows[r][c]))return false;rows[r][c]=value;}return out.write().size()<=65536;
    }
    bool check(wxString& message)
    {
        ArenaState current;if(!capture(current)){message=wxS("Invalid arena settings table.");return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-arena-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writeArenaRequest(request.path,current))return false;wxWindowDisabler guard;return run({wxS("arena-editor-check"),source_,wxS("--source"),request.path},message);
    }
    bool exercise()
    {
        wxString message;for(int r=0;r<3;++r)if(!grid_->IsReadOnly(r,1))return false;
        grid_->SetCellValue(3,1,wxS("0"));if(check(message))return false;
        grid_->SetCellValue(3,1,wxS("99"));if(check(message))return false;
        grid_->SetCellValue(3,1,wxS("13"));if(!check(message)){global::error=message.utf8_string();return false;}return true;
    }

private:
    wxString source_;ArenaState state_;wxGrid* grid_=nullptr;
};
void editArena(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();
    if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered arena map definition."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-arena-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-arena-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("arena-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    ArenaState state;if(!readArenaModel(files.model,state)){report(window,wxS("Invalid arena snapshot."),true);return;}ArenaEditorDialog dialog(window,root,state);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeArenaRequest(files.state,state)){report(window,wxS("Unable to write arena settings."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("arena-editor-save"),root,wxS("--source"),files.state});
}
wxString chooseArena(wxWindow* window,const wxString& root,const wxString& title)
{
    wxString output;if(!run({wxS("arena-maps"),root},output)){report(window,output,true);return {};}
    output.Trim();if(output.empty()){report(window,wxS("Place arena player starts in a map first."),true);return {};}
    auto maps=wxSplit(output,'\n');for(auto& map:maps)map.Trim();
    wxSingleChoiceDialog choose(window,wxS("Choose an arena map. Play opens a solo test session; close the game to return to editing."),title,maps);
    return choose.ShowModal()==wxID_OK?choose.GetStringSelection():wxString{};
}
void compileArena(wxWindow* window,bool runtime=false)
{
    auto root=project(window,true);if(root.empty())return;auto id=chooseArena(window,root,runtime?wxS("Export Arena Mod"):wxS("Compile Arena Preview"));if(id.empty())return;
    wxFileDialog target(window,wxS("Save outside the authoring mod"),{},runtime?wxS("arena.ssamod"):wxS("arena-preview.zip"),runtime?wxS("SSA runtime mod (*.ssamod)|*.ssamod"):wxS("SSA arena preview (*.zip)|*.zip"),wxFD_SAVE|wxFD_OVERWRITE_PROMPT);
    if(target.ShowModal()!=wxID_OK)return;wxString message;wxWindowDisabler guard;
    bool ok=run({runtime?wxS("export-arena"):wxS("compile-arena"),root,wxS("--map-id"),id,wxS("--output"),target.GetPath()},message);report(window,message,!ok);
}
wxString arenaPlayFile(wxWindow* window,const char* relative,const wxString& title,const wxString& filter)
{
    wxFileName candidate(wxString::FromUTF8(app::path(relative,app::Dir::Executable)));candidate.Normalize();
    if(candidate.FileExists())return candidate.GetFullPath();
    wxFileDialog choose(window,title,{},{},filter,wxFD_OPEN|wxFD_FILE_MUST_EXIST);return choose.ShowModal()==wxID_OK?choose.GetPath():wxString{};
}
void playArena(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto id=chooseArena(window,root,wxS("Play Arena"));if(id.empty())return;
    auto game=arenaPlayFile(window,"../../../native-windows/Release/ssa_native_game.exe",wxS("Select SSA native game"),wxS("Native game (*.exe)|*.exe"));if(game.empty())return;
    auto rom=arenaPlayFile(window,"../../../../orig/SSA.gba",wxS("Select original SSA ROM"),wxS("GBA ROM (*.gba)|*.gba"));if(rom.empty())return;
    wxString message;bool ok;{wxWindowDisabler guard;wxBusyCursor busy;ok=run({wxS("arena-play"),root,wxS("--map-id"),id,wxS("--game"),game,wxS("--rom"),rom},message);}
    if(!ok)report(window,message,true);
}
bool arenaEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_ARENA_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_ARENA_TEST_ARCHIVE"),&packed))return false;
    auto* menus=maineditor::window()->GetMenuBar();
    for(auto label:{"Arena Settings...","Compile Arena Preview...","Export Arena Mod...","Play Arena..."})if(!menus || menus->FindMenuItem(wxS("SSA"),wxString::FromUTF8(label))==wxNOT_FOUND)return false;
    unsigned index=0;
    for(const auto& source:{folder,packed}){
        auto model=wxFileName::CreateTempFileName(directory+wxS("/arena-model-")),request=directory+wxS("/arena-state.bin");wxString message;const char* path="definitions/map/first.map.json";
        auto fail=[&](const char* step){wxFile f(directory+wxS("/arena-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("arena-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open");
        ArenaState state;if(!readArenaModel(model,state))return fail("model");ArenaEditorDialog dialog(maineditor::window(),source,state);
        if(!dialog.exercise() || !dialog.capture(state) || !writeArenaRequest(request,state))return fail("controls");auto expected=state.tables;
        if(!run({wxS("arena-editor-save"),source,wxS("--source"),request},message))return fail("save");
        if(!openProjectPath(source))return fail("reopen");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !archive->entryAtPath("maps/first.udmf") || !manager()->closeArchive(archive))return fail("reopen entries");
        if(run({wxS("arena-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/arena-reopened-"));
        if(!run({wxS("arena-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readArenaModel(model,state))return fail("reopen model");
        if(expected[0].rows!=state.tables[0].rows)return fail("saved values");
        auto output=directory+wxString::Format("/arena-compiled-%u.zip",index++);
        if(!run({wxS("compile-arena"),source,wxS("--map-id"),wxS("arena:map/first"),wxS("--output"),output},message))return fail("compile action");
        auto package=directory+wxString::Format("/arena-package-%u.ssamod",index-1);
        if(!run({wxS("export-arena"),source,wxS("--map-id"),wxS("arena:map/first"),wxS("--output"),package},message))return fail("export action");
        wxString game,rom,cache;
        if(!wxGetEnv(wxS("SSA_ARENA_TEST_GAME"),&game) || !wxGetEnv(wxS("SSA_ARENA_TEST_ROM"),&rom) || !wxGetEnv(wxS("SSA_ARENA_TEST_CACHE"),&cache))return fail("play configuration");
        if(!run({wxS("arena-play"),source,wxS("--map-id"),wxS("arena:map/first"),wxS("--game"),game,wxS("--rom"),rom,wxS("--cache-dir"),cache,wxS("--frames"),wxS("360")},message))return fail("play action");
        wxFile playlog(directory+wxString::Format("/arena-play-%u.log",index),wxFile::write);if(!playlog.IsOpened() || !playlog.Write(message))return fail("play log");
    }
    wxFile result(directory+wxS("/arena-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: arena schedule choice, read-only identity/counts, invalid schedule rejection, folder/GRO save/reopen, stale rejection, compile and native source play\n"));
}
}
