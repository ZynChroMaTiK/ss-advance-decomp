namespace
{
struct AudioTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct AudioState
{
    vector<uint8_t> prefix;string kind;vector<AudioTable> tables;
    static vector<AudioTable> layout(const string& kind)
    {
        if(kind=="music")return {{"fields",2,3,{}}};
        if(kind=="sound")return {{"fields",2,6,{}}};
        if(kind=="emitter")return {{"fields",2,4,{}}};
        if(kind=="map")return {{"fields",2,1,{}},{"musicEvents",2,64,{}},{"soundEvents",2,64,{}},{"ambientEmitters",6,16,{}}};
        if(kind=="replacements")return {{"soundtrack",2,24,{}},{"sounds",2,110,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSAAED01",8))return false;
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
using AudioChoices=std::map<string,wxArrayString>;
bool readAudioModel(const wxString& path,AudioState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"xm","wav","music","sound","emitter","event"})
    {
        auto* list=archive.entryAtPath(string(name)+".txt");if(!list || list->size()>4*1024*1024)return false;
        choices[name]=wxSplit(wxString::FromUTF8(list->data().asString()),'\n');
    }
    return true;
}
bool writeAudioRequest(const wxString& path,const AudioState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);
    return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class AudioEditorDialog final : public wxDialog
{
public:
    AudioEditorDialog(wxWindow* parent,const wxString& source,const AudioState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Audio settings - ")+wxString::FromUTF8(state.kind),wxDefaultPosition,wxSize(1040,650),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),
        source_(source),state_(state),choices_(choices)
    {
        SetMinSize(wxSize(820,520));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Select existing assets and events. XM uses the FT2 profile; WAV uses signed 16-bit PCM (up to 10 seconds).\n"
            "A blank music-event asset stops music; remove its row to leave music unchanged. Ambient positions are absolute world X/Y/Z.\n"
            "Original SFX replacements require mono, nonlooping definitions. Edit XM notes in OpenMPT and WAV samples in Audacity.")),0,wxALL|wxEXPAND,10);
        tabs_=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<state.tables.size();++i)
        {
            auto table=state.tables[i];auto* panel=new wxPanel(tabs_);auto* body=new wxBoxSizer(wxVERTICAL);
            auto* grid=new wxGrid(panel,wxID_ANY);grid->CreateGrid(0,table.columns);grids_.push_back(grid);
            vector<string> labels;
            if(table.name=="fields")labels={"Property","Value"};
            else if(table.name=="ambientEmitters")labels={"Emitter","X","Y","Z","Start event","Stop event"};
            else if(table.name=="soundtrack" || table.name=="sounds")labels={"Original target","Asset"};
            else labels={"Event",table.name=="musicEvents"?"Music (blank = stop)":"One-shot sound"};
            for(unsigned c=0;c<table.columns;++c){grid->SetColLabelValue(c,wxString::FromUTF8(labels[c]));grid->SetColSize(c,table.columns==2?(c?530:240):(c==0?290:c>=4?170:65));}
            body->Add(grid,1,wxEXPAND|wxALL,6);
            for(auto row:table.rows)append(i,row);
            if(table.name!="fields")
            {
                auto* row=new wxBoxSizer(wxHORIZONTAL);auto* add=new wxButton(panel,wxID_ANY,wxS("Add"));auto* remove=new wxButton(panel,wxID_ANY,wxS("Remove selected"));
                row->Add(add,0,wxRIGHT,6);row->Add(remove);body->Add(row,0,wxALL,6);
                add->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){append(i,vector<string>(state_.tables[i].columns));});
                remove->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){auto* grid=grids_[i];int r=grid->GetGridCursorRow();if(r>=0 && r<grid->GetNumberRows())grid->DeleteRows(r);});
            }
            panel->SetSizer(body);wxString label=wxString::FromUTF8(table.name);
            if(table.name=="fields")label=wxS("Settings");else if(table.name=="musicEvents")label=wxS("Music events");else if(table.name=="soundEvents")label=wxS("Sound events");
            else if(table.name=="ambientEmitters")label=wxS("Ambient emitters");else if(table.name=="soundtrack")label=wxS("Original soundtrack");else label=wxS("Original sound effects");
            tabs_->AddPage(panel,label);
        }
        root->Add(tabs_,1,wxEXPAND|wxLEFT|wxRIGHT,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);
        auto* validate=new wxButton(this,wxID_ANY,wxS("Validate audio"));bottom->Add(validate,0,wxRIGHT,10);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));
        FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(AudioState& out)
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
        AudioState current;if(!capture(current)){message=wxS("Invalid audio table size or property name.");return false;}
        struct Request{wxString path=wxFileName::CreateTempFileName(wxS("ssa-audio-check-"));~Request(){wxRemoveFile(path);}} request;
        if(!writeAudioRequest(request.path,current)){message=wxS("Unable to write audio settings.");return false;}
        wxWindowDisabler guard;return run({wxS("audio-editor-check"),source_,wxS("--source"),request.path},message);
    }
    bool exercise()
    {
        AudioState value;wxString message;if(!capture(value))return false;
        if(state_.kind=="music")
        {
            grids_[0]->SetCellValue(1,1,wxS("nan"));if(check(message))return false;grids_[0]->SetCellValue(1,1,wxS("0.5"));grids_[0]->SetCellValue(2,1,wxS("finish"));
        }
        else if(state_.kind=="sound")
        {
            grids_[0]->SetCellValue(3,1,wxS("true"));if(check(message))return false;grids_[0]->SetCellValue(3,1,wxS("false"));
            grids_[0]->SetCellValue(1,1,wxS("0.5"));grids_[0]->SetCellValue(4,1,wxS("7"));grids_[0]->SetCellValue(5,1,wxS("3"));
        }
        else if(state_.kind=="emitter")
        {
            grids_[0]->SetCellValue(3,1,wxS("level-start"));if(check(message))return false;grids_[0]->SetCellValue(3,1,wxS("event"));grids_[0]->SetCellValue(1,1,wxS("640"));
        }
        else if(state_.kind=="map")
        {
            grids_[0]->SetCellValue(0,1,wxS("campaign:music/theme"));append(1,{"missing","campaign:music/theme"});if(check(message))return false;
            grids_[1]->SetCellValue(0,0,wxS("start"));append(1,{"stop",""});append(2,{"stop","campaign:sound/shot"});
            grids_[3]->SetCellValue(0,1,wxS("-100"));if(check(message))return false;grids_[3]->SetCellValue(0,1,wxS("160"));
        }
        else if(state_.kind=="replacements")
        {
            append(0,{"music/134","campaign:music/theme"});if(check(message))return false;grids_[0]->SetCellValue(grids_[0]->GetNumberRows()-1,0,wxS("music/111"));
            append(1,{"sound/008","campaign:sound/shot"});
        }
        if(!check(message)){global::error=message.utf8_string();return false;}return capture(value);
    }
private:
    wxString source_;AudioState state_;AudioChoices choices_;wxNotebook* tabs_=nullptr;vector<wxGrid*> grids_;
    void choice(wxGrid* grid,int row,int col,const wxArrayString& values,bool blank=false)
    {
        auto options=values;if(blank && options.Index(wxEmptyString)==wxNOT_FOUND)options.Insert(wxEmptyString,0);
        grid->SetCellEditor(row,col,new wxGridCellChoiceEditor(options,true));
    }
    void append(unsigned index,const vector<string>& row)
    {
        const auto& table=state_.tables[index];auto* grid=grids_[index];if(unsigned(grid->GetNumberRows())>=table.limit || row.size()!=table.columns)return;
        int r=grid->GetNumberRows();grid->AppendRows();for(unsigned c=0;c<row.size();++c)grid->SetCellValue(r,c,wxString::FromUTF8(row[c]));
        if(table.name=="fields")
        {
            grid->SetReadOnly(r,0);auto key=row[0];
            if(key=="module")choice(grid,r,1,choices_["xm"]);else if(key=="sample")choice(grid,r,1,choices_["wav"]);
            else if(key=="sound")choice(grid,r,1,choices_["sound"]);else if(key=="level")choice(grid,r,1,choices_["music"],true);
            else if(key=="loop")choice(grid,r,1,state_.kind=="music"?wxArrayString{wxS("repeat"),wxS("finish")}:wxArrayString{wxS("true"),wxS("false")});
            else if(key=="spatial")choice(grid,r,1,{wxS("mono"),wxS("none")});else if(key=="activation")choice(grid,r,1,{wxS("level-start"),wxS("event")});
        }
        else if(table.name=="ambientEmitters")
        {
            choice(grid,r,0,choices_["emitter"]);choice(grid,r,4,choices_["event"],true);choice(grid,r,5,choices_["event"],true);
        }
        else
        {
            bool music=table.name=="musicEvents" || table.name=="soundtrack";wxArrayString targets;
            if(table.name=="musicEvents" || table.name=="soundEvents")targets=choices_["event"];
            else if(music){for(int n=110;n<=133;++n)targets.Add(wxString::Format(wxS("music/%d"),n));}
            else{for(int n=0;n<110;++n)targets.Add(wxString::Format(wxS("sound/%03d"),n));}
            choice(grid,r,0,targets);choice(grid,r,1,choices_[music?"music":"sound"],table.name=="musicEvents");
        }
    }
};
void editAudio(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();
    if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a music, sound, emitter or map definition, or mod.json for original replacements."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-audio-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-audio-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("audio-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    AudioState state;AudioChoices choices;if(!readAudioModel(files.model,state,choices)){report(window,wxS("Invalid audio snapshot."),true);return;}
    AudioEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeAudioRequest(files.state,state)){report(window,wxS("Unable to write audio changes."),true);return;}
    if(project(window,true)!=root)return;operate(window,root,{wxS("audio-editor-save"),root,wxS("--source"),files.state});
}
bool audioEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_AUDIO_TEST_PROJECT"),&folder))return true;
    if(!wxGetEnv(wxS("SSA_AUDIO_TEST_ARCHIVE"),&packed))return false;
    for(const auto& source:{folder,packed})for(const auto* path:{"definitions/music/theme.music.json","definitions/sound/shot.sound.json","definitions/emitter/hum.emitter.json","definitions/map/first.map.json","mod.json"})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/audio-model-")),request=directory+wxS("/audio-state.bin");wxString message;
        if(!run({wxS("audio-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return false;
        AudioState state;AudioChoices choices;if(!readAudioModel(model,state,choices))return false;
        AudioEditorDialog dialog(maineditor::window(),source,state,choices);if(!dialog.exercise() || !dialog.capture(state) || !writeAudioRequest(request,state))return false;
        auto expected=state.tables;
        if(!run({wxS("audio-editor-save"),source,wxS("--source"),request},message)){global::error=message.utf8_string();return false;}
        if(!openProjectPath(source))return false;auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !manager()->closeArchive(archive))return false;
        if(run({wxS("audio-editor-save"),source,wxS("--source"),request},message))return false;
        model=wxFileName::CreateTempFileName(directory+wxS("/audio-reopened-"));
        if(!run({wxS("audio-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readAudioModel(model,state,choices))return false;
        for(unsigned i=0;i<expected.size();++i)if(expected[i].rows!=state.tables[i].rows)return false;
    }
    wxFile report_file(directory+wxS("/audio-editor-result.txt"),wxFile::write);
    return report_file.IsOpened() && report_file.Write(wxS("PASS: five audio inspectors, real grids/choices, invalid gain/original loop/activation/event/position/target rejection, folder/GRO save/reopen and stale rejection\n"));
}
}
