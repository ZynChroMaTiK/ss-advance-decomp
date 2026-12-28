namespace
{
struct StoryState
{
    vector<uint8_t> prefix;string kind,value;bool carry=false;vector<vector<string>> rows[2];
    unsigned tables() const{return kind=="campaign"?2:1;}
    unsigned columns(unsigned i) const{return kind=="campaign" && i==0?1:3;}
    unsigned limit(unsigned i) const{return kind=="campaign"?(i?17:16):4;}
    bool read(const MemChunk& data)
    {
        if(data.size()<60 || data.size()>65536 || memcmp(data.data(),"SSACED01",8))return false;size_t at=40;bool ok=true;
        auto word=[&](){if(at+4>data.size()){ok=false;return uint32_t(0);}auto* p=data.data()+at;at+=4;return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        auto text=[&](){auto n=word();if(!ok || n>2047 || at+n>data.size()){ok=false;return string{};}string s(reinterpret_cast<const char*>(data.data()+at),n);at+=n;if(s.find('\0')!=string::npos)ok=false;return s;};
        auto path=text();kind=text();if(!ok || path.empty() || (kind!="campaign" && kind!="cutscene"))return false;prefix.assign(data.data(),data.data()+at);value=text();auto flag=word();if(flag>1)return false;carry=flag!=0;
        for(unsigned i=0;i<tables();++i){rows[i].clear();auto count=word();if(!ok || count>limit(i))return false;for(unsigned r=0;r<count;++r){vector<string> row;for(unsigned c=0;c<columns(i);++c)row.push_back(text());rows[i].push_back(row);}}
        return ok && at==data.size();
    }
    vector<uint8_t> write() const
    {
        auto out=prefix;auto word=[&](uint32_t n){for(unsigned i=0;i<4;++i)out.push_back(uint8_t(n>>(i*8)));};auto text=[&](const string& s){word(unsigned(s.size()));out.insert(out.end(),s.begin(),s.end());};
        text(value);word(carry);for(unsigned i=0;i<tables();++i){word(unsigned(rows[i].size()));for(auto row:rows[i])for(auto v:row)text(v);}return out;
    }
};
bool writeStoryRequest(const wxString& path,const StoryState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
bool readStoryModel(const wxString& path,StoryState& state,AudioChoices& choices,wxString& palette)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");auto* pal=archive.entryAtPath("palette.txt");
    if(!data || !pal || pal->size()>2047 || !state.read(data->data()))return false;palette=wxString::FromUTF8(pal->data().asString());choices.clear();
    for(const auto* name:{"maps","cutscenes","images"}){auto* entry=archive.entryAtPath(string(name)+".txt");if(!entry || entry->size()>4*1024*1024)return false;choices[name]=wxSplit(wxString::FromUTF8(entry->data().asString()),'\n');}return true;
}
class StoryEditorDialog final : public wxDialog
{
public:
    StoryEditorDialog(wxWindow* parent,const wxString& source,const StoryState& state,const AudioChoices& choices,const wxString& palette):
        wxDialog(parent,wxID_ANY,state.kind=="campaign"?wxS("Campaign order and stories"):wxS("Story panels"),wxDefaultPosition,wxSize(1130,700),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state),choices_(choices)
    {
        SetMinSize(wxSize(920,560));bool campaign=state.kind=="campaign";auto* root=new wxBoxSizer(wxVERTICAL);auto* settings=new wxBoxSizer(wxHORIZONTAL);
        settings->Add(new wxStaticText(this,wxID_ANY,campaign?wxS("Campaign title"):wxS("Story music")),0,wxALIGN_CENTER_VERTICAL|wxRIGHT,8);
        if(campaign){title_=new wxTextCtrl(this,wxID_ANY,wxString::FromUTF8(state.value));settings->Add(title_,1,wxRIGHT,10);carry_=new wxCheckBox(this,wxID_ANY,wxS("Carry inventory between maps"));carry_->SetValue(state.carry);settings->Add(carry_,0,wxALIGN_CENTER_VERTICAL);}
        else{music_=new wxComboBox(this,wxID_ANY,wxString::FromUTF8(state.value),wxDefaultPosition,wxDefaultSize,wxArrayString{wxEmptyString,wxS("base:music/unused-72"),wxS("base:music/unused-79"),wxS("base:music/unused-80")},wxCB_DROPDOWN);settings->Add(music_,1,wxRIGHT,10);settings->Add(new wxStaticText(this,wxID_ANY,wxS("Palette: ")+palette),0,wxALIGN_CENTER_VERTICAL);}
        root->Add(settings,0,wxALL|wxEXPAND,10);
        root->Add(new wxStaticText(this,wxID_ANY,campaign?
            wxS("The first map is the entry. Maps need an existing named exit and one matching exit sector.\nApply updates exit targets to follow this order; shared-campaign conflicts are rejected. Chapter-end stories follow nonfinal maps.\nStories use the original controller. Campaign titles allow 127 ASCII characters, or 63 when stories are bound."):
            wxS("1..4 panels: opaque 128x128 indexed image, ASCII text and base hold of 1000..600000 ms.\nDouble-click text to edit multiple lines. Text allows 2047 characters and 48 line breaks; '*' markup is unsupported.\nThe original controller adds scrolling/fades. Panels stay skippable, with normal-entry replay; geometry and NETRICSA are unchanged.")),0,wxLEFT|wxRIGHT|wxBOTTOM|wxEXPAND,10);
        auto* body=new wxBoxSizer(wxHORIZONTAL);tabs_=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<state.tables();++i)
        {
            auto* panel=new wxPanel(tabs_);auto* column=new wxBoxSizer(wxVERTICAL);auto* grid=new wxGrid(panel,wxID_ANY);grids_[i]=grid;grid->CreateGrid(0,state.columns(i));
            vector<string> labels=campaign?(i?vector<string>{"Story event","After map (chapter-end only)","Cutscene"}:vector<string>{"Map (ordered)"}):vector<string>{"Image","Text","Base hold (ms)"};
            for(unsigned c=0;c<labels.size();++c){grid->SetColLabelValue(c,wxString::FromUTF8(labels[c]));grid->SetColSize(c,campaign?(i? (c?350:140):800):(c==0?220:c==1?340:110));}
            column->Add(grid,1,wxEXPAND|wxALL,5);for(auto row:state.rows[i])append(i,row);
            auto* row=new wxBoxSizer(wxHORIZONTAL);auto add=new wxButton(panel,wxID_ANY,wxS("Add"));auto remove=new wxButton(panel,wxID_ANY,wxS("Remove selected"));auto up=new wxButton(panel,wxID_ANY,wxS("Up"));auto down=new wxButton(panel,wxID_ANY,wxS("Down"));
            for(auto* b:{add,remove,up,down})row->Add(b,0,wxRIGHT,5);column->Add(row,0,wxALL,5);
            add->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){vector<string> row(state_.columns(i));if(state_.kind=="cutscene")row[2]="2000";append(i,row);invalidate();});
            remove->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){auto* g=grids_[i];g->SaveEditControlValue();int r=g->GetGridCursorRow();if(r>=0 && r<g->GetNumberRows())g->DeleteRows(r);invalidate();});
            up->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){move(i,-1);});down->Bind(wxEVT_BUTTON,[this,i](wxCommandEvent&){move(i,1);});
            grid->Bind(wxEVT_GRID_CELL_CHANGED,[this](wxGridEvent& e){invalidate();e.Skip();});grid->Bind(wxEVT_GRID_SELECT_CELL,[this](wxGridEvent& e){invalidate();e.Skip();});
            panel->SetSizer(column);tabs_->AddPage(panel,campaign?(i?wxS("Story events"):wxS("Map order")):wxS("Panels"));
        }
        body->Add(tabs_,1,wxEXPAND);
        if(!campaign)
        {
            auto* preview=new wxBoxSizer(wxVERTICAL);canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(280,300));canvas_->SetMinSize(wxSize(260,280));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);preview->Add(canvas_,1,wxEXPAND);
            status_=new wxStaticText(this,wxID_ANY,wxS("Select a panel to compile its image."));preview->Add(status_,0,wxTOP|wxBOTTOM,8);auto* button=new wxButton(this,wxID_ANY,wxS("Preview selected image"));preview->Add(button);
            button->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(!check(message,true))report(this,message,true);});body->Add(preview,0,wxEXPAND|wxLEFT,10);
            canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(canvas_);draw(dc);});
        }
        root->Add(body,1,wxEXPAND|wxLEFT|wxRIGHT,10);auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate changes"));bottom->Add(validate);bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxEXPAND|wxALL,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(StoryState& out)
    {
        out=state_;out.value=title_?title_->GetValue().utf8_string():music_->GetValue().utf8_string();out.carry=carry_ && carry_->GetValue();if(out.value.size()>2047)return false;
        for(unsigned i=0;i<out.tables();++i){auto* grid=grids_[i];grid->SaveEditControlValue();out.rows[i].clear();if(unsigned(grid->GetNumberRows())>out.limit(i))return false;
            for(int r=0;r<grid->GetNumberRows();++r){vector<string> row;for(unsigned c=0;c<out.columns(i);++c){auto value=grid->GetCellValue(r,c).utf8_string();if(value.size()>2047 || value.find('\0')!=string::npos)return false;row.push_back(value);}out.rows[i].push_back(row);}}
        return out.write().size()<=65536;
    }
    bool check(wxString& message,bool preview=false)
    {
        StoryState current;if(!capture(current)){message=wxS("Editor text or table exceeds the supported limits.");return false;}
        struct Files{wxString input=wxFileName::CreateTempFileName(wxS("ssa-story-check-")),output=wxFileName::CreateTempFileName(wxS("ssa-story-preview-"));~Files(){wxRemoveFile(input);wxRemoveFile(output);}} files;
        if(!writeStoryRequest(files.input,current)){message=wxS("Unable to write campaign request.");return false;}
        vector<wxString> args={preview?wxS("story-editor-preview"):wxS("story-editor-check"),source_,wxS("--source"),files.input};
        if(preview){int r=grids_[0]->GetGridCursorRow();if(r<0 || r>=grids_[0]->GetNumberRows()){message=wxS("Select a panel first.");return false;}args.insert(args.end(),{wxS("--name"),wxString::Format(wxS("%d"),r),wxS("--output"),files.output});}
        wxWindowDisabler guard;if(!run(args,message))return false;
        if(preview){ZipArchive archive;if(!archive.open(files.output.utf8_string()))return false;auto* entry=archive.entryAtPath("preview.png");if(!entry)return false;wxMemoryInputStream stream(entry->rawData(),entry->size());wxImage image(stream,wxBITMAP_TYPE_PNG);
            if(!image.IsOk() || image.GetWidth()!=128 || image.GetHeight()!=128){message=wxS("Invalid compiled story image.");return false;}image_=image;status_->SetLabel(wxS("128 x 128 | original indexed artwork"));canvas_->Refresh();}
        return true;
    }
    bool exercise(const wxString& screenshot)
    {
        wxString message;StoryState state;if(!capture(state))return false;
        if(state_.kind=="campaign")
        {
            grids_[0]->SetGridCursor(0,0);move(0,1);move(0,-1);append(0,{"campaign:map/first"});if(check(message))return false;grids_[0]->DeleteRows(grids_[0]->GetNumberRows()-1);
            grids_[0]->SetGridCursor(0,0);move(0,1);title_->SetValue(wxS("Edited campaign"));carry_->SetValue(false);
            append(1,{"chapter-end","campaign:map/first","campaign:cutscene/intro"});if(check(message))return false;grids_[1]->SetCellValue(grids_[1]->GetNumberRows()-1,1,wxS("campaign:map/second"));
            if(!check(message)){global::error=message.utf8_string();return false;}
        }
        else
        {
            grids_[0]->SetCellValue(0,2,wxS("999"));if(check(message))return false;grids_[0]->SetCellValue(0,2,wxS("2500"));grids_[0]->SetCellValue(0,1,wxS("Arrival\n\nFollow the signal."));
            append(0,{"images/story-next.png","The next panel.","3000"});grids_[0]->SetGridCursor(0,0);move(0,1);move(0,-1);music_->SetValue(wxS("base:music/unused-79"));
            if(!check(message,true)){global::error=message.utf8_string();return false;}Layout();wxBitmap bitmap(canvas_->GetClientSize());wxMemoryDC dc(bitmap);draw(dc);dc.SelectObject(wxNullBitmap);if(!bitmap.ConvertToImage().SaveFile(screenshot,wxBITMAP_TYPE_PNG))return false;
        }
        return capture(state);
    }
private:
    wxString source_;StoryState state_;AudioChoices choices_;wxGrid* grids_[2]{};wxNotebook* tabs_=nullptr;wxTextCtrl* title_=nullptr;wxComboBox* music_=nullptr;wxCheckBox* carry_=nullptr;wxPanel* canvas_=nullptr;wxStaticText* status_=nullptr;wxImage image_;
    void choice(wxGrid* grid,int r,int c,wxArrayString options,bool blank=false){if(blank)options.Insert(wxEmptyString,0);grid->SetCellEditor(r,c,new wxGridCellChoiceEditor(options,true));}
    void append(unsigned i,const vector<string>& row)
    {
        auto* grid=grids_[i];if(unsigned(grid->GetNumberRows())>=state_.limit(i) || row.size()!=state_.columns(i))return;int r=grid->GetNumberRows();grid->AppendRows();for(unsigned c=0;c<row.size();++c)grid->SetCellValue(r,c,wxString::FromUTF8(row[c]));
        if(state_.kind=="campaign")
        {
            if(i){choice(grid,r,0,{wxS("intro"),wxS("chapter-end"),wxS("ending")});choice(grid,r,1,choices_["maps"],true);choice(grid,r,2,choices_["cutscenes"]);}else choice(grid,r,0,choices_["maps"]);
        }
        else{choice(grid,r,0,choices_["images"]);grid->SetCellEditor(r,1,new wxGridCellAutoWrapStringEditor());grid->SetCellRenderer(r,1,new wxGridCellAutoWrapStringRenderer());grid->SetRowSize(r,105);}
    }
    void move(unsigned i,int delta){auto* grid=grids_[i];grid->SaveEditControlValue();int r=grid->GetGridCursorRow(),other=r+delta;if(r<0 || other<0 || other>=grid->GetNumberRows())return;for(int c=0;c<grid->GetNumberCols();++c){auto value=grid->GetCellValue(r,c);grid->SetCellValue(r,c,grid->GetCellValue(other,c));grid->SetCellValue(other,c,value);}grid->SetGridCursor(other,0);invalidate();}
    void invalidate(){image_=wxImage();if(status_)status_->SetLabel(wxS("Compile preview after selecting or editing."));if(canvas_)canvas_->Refresh();}
    void draw(wxDC& dc){dc.SetBackground(wxBrush(wxColour(42,42,46)));dc.Clear();if(!image_.IsOk())return;auto size=canvas_->GetClientSize();dc.DrawBitmap(wxBitmap(image_.Scale(256,256,wxIMAGE_QUALITY_NEAREST)),(size.x-256)/2,(size.y-256)/2,true);}
};
void editStory(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a campaign or cutscene definition first."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-story-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-story-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message,palette;if(!run({wxS("story-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    StoryState state;AudioChoices choices;if(!readStoryModel(files.model,state,choices,palette)){report(window,wxS("Invalid campaign snapshot."),true);return;}StoryEditorDialog dialog(window,root,state,choices,palette);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeStoryRequest(files.state,state)){report(window,wxS("Unable to write campaign changes."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("story-editor-save"),root,wxS("--source"),files.state});
}
bool storyEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_STORY_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_STORY_TEST_ARCHIVE"),&packed))return false;unsigned index=0;
    for(const auto& source:{folder,packed})for(const auto* path:{"definitions/campaign/main.campaign.json","definitions/cutscene/intro.cutscene.json"})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/story-model-")),request=directory+wxS("/story-state.bin");wxString message,palette;
        auto fail=[&](const char* step){wxFile file(directory+wxS("/story-editor-result.txt"),wxFile::write);if(file.IsOpened())file.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("story-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open");StoryState state;AudioChoices choices;if(!readStoryModel(model,state,choices,palette))return fail("read");
        StoryEditorDialog dialog(maineditor::window(),source,state,choices,palette);if(!dialog.exercise(directory+wxString::Format(wxS("/story-preview-%u.png"),index++)) || !dialog.capture(state) || !writeStoryRequest(request,state))return fail("controls");auto expected=state;
        if(!run({wxS("story-editor-save"),source,wxS("--source"),request},message))return fail("save");if(!openProjectPath(source))return fail("open project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !manager()->closeArchive(archive))return fail("reopen archive");
        if(run({wxS("story-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/story-reopened-"));
        if(!run({wxS("story-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readStoryModel(model,state,choices,palette))return fail("reopen snapshot");
        if(state.value!=expected.value || state.carry!=expected.carry || state.rows[0]!=expected.rows[0] || state.rows[1]!=expected.rows[1])return fail("saved values");
    }
    wxFile file(directory+wxS("/story-editor-result.txt"),wxFile::write);return file.IsOpened() && file.Write(wxS("PASS: campaign/panel grids, multiline text, reorder, entry/exit retargeting, story events, hold/duplicate/final-chapter rejection, compiled image preview, folder/GRO save/reopen and stale rejection\n"));
}
}
