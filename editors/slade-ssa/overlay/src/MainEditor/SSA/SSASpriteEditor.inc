// Included by SSAIntegration.cpp; uses its saved-project and backend helpers.
namespace
{
struct SpriteFrame { string name; int32_t x,y,w,h,px,py; };
struct SpriteStep { uint32_t frame,ticks; };
struct SpriteState
{
    vector<uint8_t> prefix;
    unsigned directions=1;bool loop=true;
    vector<SpriteFrame> frames;vector<SpriteStep> steps;
    bool read(const MemChunk& bytes)
    {
        if(bytes.size()<60 || bytes.size()>65536 || memcmp(bytes.data(),"SSASPR01",8))return false;
        size_t at=40;bool ok=true;
        auto word=[&](){if(at+4>bytes.size()){ok=false;return uint32_t(0);}const auto* p=bytes.data()+at;at+=4;return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
        auto text=[&](){auto n=word();if(!ok || !n || n>1024 || n>bytes.size()-at){ok=false;return string{};}string s(reinterpret_cast<const char*>(bytes.data()+at),n);at+=n;if(s.find('\0')!=string::npos)ok=false;return s;};
        text();if(!ok)return false;prefix.assign(bytes.data(),bytes.data()+at);
        directions=word();auto count=word(),length=word(),loops=word();
        if(!ok || (directions!=1 && directions!=8) || !count || count>256 || count%directions || count/directions>32 || !length || length>64 || loops>1)return false;
        loop=loops!=0;frames.clear();steps.clear();
        for(unsigned i=0;i<count;++i){SpriteFrame f{};f.name=text();f.x=word();f.y=word();f.w=word();f.h=word();f.px=word();f.py=word();frames.push_back(f);}
        for(unsigned i=0;i<length;++i){auto frame=word(),ticks=word();if(frame>=count/directions || !ticks || ticks>3600)return false;steps.push_back({frame,ticks});}
        return ok && at==bytes.size();
    }
    vector<uint8_t> write() const
    {
        vector<uint8_t> bytes=prefix;
        auto word=[&](uint32_t n){for(unsigned i=0;i<4;++i)bytes.push_back(uint8_t(n>>(8*i)));};
        word(directions);word(unsigned(frames.size()));word(unsigned(steps.size()));word(loop);
        for(const auto& f:frames){word(unsigned(f.name.size()));bytes.insert(bytes.end(),f.name.begin(),f.name.end());word(f.x);word(f.y);word(f.w);word(f.h);word(f.px);word(f.py);}
        for(const auto& s:steps){word(s.frame);word(s.ticks);}return bytes;
    }
    unsigned pose(uint64_t tick) const
    {
        uint64_t total=0;for(auto s:steps)total+=s.ticks;
        if(!total || steps.empty())return 0;
        if(loop)tick%=total;else if(tick>=total)return steps.back().frame;
        for(auto s:steps){if(tick<s.ticks)return s.frame;tick-=s.ticks;}return 0;
    }
};

class SpriteTimelineDialog final : public wxDialog
{
public:
    SpriteTimelineDialog(wxWindow* parent,const SpriteState& state,const wxImage& atlas) :
        wxDialog(parent,wxID_ANY,wxS("Scenery timeline and pivots"),wxDefaultPosition,wxSize(1100,760),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),
        state_(state),atlas_(atlas),timer_(this)
    {
        SetMinSize(wxSize(880,600));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Edit passive scenery only. Frames are grouped by direction; timing uses first-direction pose numbers.\n"
            "Click the preview to set its pivot. Apply pads the atlas to bottom-centre; visible pixels below the pivot are rejected.\n"
            "Animation needs a sector-tree gameplay map. Canvases: 8..128 px ordinary, up to 512 wide. Collision stays unchanged; check clearance after applying.")),0,wxEXPAND|wxALL,10);
        auto* body=new wxBoxSizer(wxHORIZONTAL);auto* tables=new wxBoxSizer(wxVERTICAL);
        frames_=new wxGrid(this,wxID_ANY);frames_->CreateGrid(0,7);
        const char* labels[]={"Frame name","X","Y","Width","Height","Pivot X","Pivot Y"};
        for(unsigned c=0;c<7;++c){frames_->SetColLabelValue(c,wxString::FromUTF8(labels[c]));frames_->SetColSize(c,c?70:145);}
        frames_->SetRowLabelSize(45);tables->Add(frames_,3,wxEXPAND|wxBOTTOM,5);
        auto* frame_tools=new wxBoxSizer(wxHORIZONTAL);
        button(frame_tools,"Add pose",[this](){addPose();});button(frame_tools,"Remove pose",[this](){removePose();});
        frame_tools->Add(new wxStaticText(this,wxID_ANY,wxS("Directions:")),0,wxALIGN_CENTER_VERTICAL|wxLEFT,10);
        directions_=new wxChoice(this,wxID_ANY);directions_->Append(wxS("1"));directions_->Append(wxS("8"));directions_->SetSelection(state.directions==8);
        frame_tools->Add(directions_,0,wxLEFT,5);tables->Add(frame_tools,0,wxEXPAND|wxBOTTOM,10);
        steps_=new wxGrid(this,wxID_ANY);steps_->CreateGrid(0,2);steps_->SetColLabelValue(0,wxS("Pose (0-based)"));steps_->SetColLabelValue(1,wxS("Ticks (60/sec)"));
        steps_->SetColSize(0,180);steps_->SetColSize(1,180);tables->Add(steps_,2,wxEXPAND|wxBOTTOM,5);
        auto* step_tools=new wxBoxSizer(wxHORIZONTAL);
        button(step_tools,"Add step",[this](){if(steps_->GetNumberRows()<64){steps_->AppendRows();auto n=steps_->GetNumberRows()-1;steps_->SetCellValue(n,0,wxS("0"));steps_->SetCellValue(n,1,wxS("6"));}});
        button(step_tools,"Remove step",[this](){auto r=steps_->GetGridCursorRow();if(r>=0 && steps_->GetNumberRows()>1)steps_->DeleteRows(r);});
        button(step_tools,"Up",[this](){moveStep(-1);});button(step_tools,"Down",[this](){moveStep(1);});
        loop_=new wxCheckBox(this,wxID_ANY,wxS("Loop"));loop_->SetValue(state.loop);step_tools->Add(loop_,0,wxALIGN_CENTER_VERTICAL|wxLEFT,10);tables->Add(step_tools,0,wxEXPAND);
        body->Add(tables,1,wxEXPAND|wxRIGHT,10);
        auto* preview=new wxBoxSizer(wxVERTICAL);canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(310,350));canvas_->SetMinSize(wxSize(250,300));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);preview->Add(canvas_,1,wxEXPAND);
        status_=new wxStaticText(this,wxID_ANY,wxS(""));preview->Add(status_,0,wxALL,6);
        auto* controls=new wxBoxSizer(wxHORIZONTAL);button(controls,"Play / pause",[this](){playing_=!playing_;if(playing_){playback_=true;clock_.Start();timer_.Start(16);}else{elapsed_+=clock_.Time();timer_.Stop();}canvas_->Refresh();});
        button(controls,"Reset",[this](){elapsed_=0;clock_.Start();canvas_->Refresh();});
        view_=new wxSpinCtrl(this,wxID_ANY);view_->SetRange(0,7);view_->SetValue(0);view_->SetToolTip(wxS("Preview direction 0..7"));controls->Add(view_,0,wxLEFT,5);preview->Add(controls,0,wxTOP,5);
        body->Add(preview,0,wxEXPAND);root->Add(body,1,wxEXPAND|wxLEFT|wxRIGHT,10);
        auto* buttons=CreateButtonSizer(wxOK|wxCANCEL);if(auto* apply=FindWindow(wxID_OK))apply->SetLabel(wxS("Apply to mod"));root->Add(buttons,0,wxALIGN_RIGHT|wxALL,10);SetSizer(root);
        fill(state);
        directions_->Bind(wxEVT_CHOICE,[this](wxCommandEvent&){switchDirections(directions_->GetSelection()==1?8:1);});
        canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){paint();});
        canvas_->Bind(wxEVT_LEFT_DOWN,[this](wxMouseEvent& event){setPivot(event.GetPosition());});
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){canvas_->Refresh();});
        frames_->Bind(wxEVT_GRID_SELECT_CELL,[this](wxGridEvent& event){playing_=false;playback_=false;elapsed_=0;timer_.Stop();event.Skip();CallAfter([this](){canvas_->Refresh();});});
        frames_->Bind(wxEVT_GRID_CELL_CHANGED,[this](wxGridEvent& event){canvas_->Refresh();event.Skip();});
        view_->Bind(wxEVT_SPINCTRL,[this](wxSpinEvent&){SpriteState s;if(!playback_ && capture(s,false)){unsigned count=unsigned(s.frames.size())/s.directions;frames_->SetGridCursor((view_->GetValue()%s.directions)*count+std::max(0,frames_->GetGridCursorRow())%count,0);}canvas_->Refresh();});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){SpriteState s;if(capture(s))EndModal(wxID_OK);else wxMessageBox(wxS("Check frame numbers, direction count and timeline durations."),wxS("Scenery timeline"),wxICON_ERROR,this);},wxID_OK);
    }
    ~SpriteTimelineDialog(){timer_.Stop();}
    bool capture(SpriteState& out,bool flush=true)
    {
        if(flush){frames_->SaveEditControlValue();steps_->SaveEditControlValue();}out=state_;out.frames.clear();out.steps.clear();out.directions=directions_->GetSelection()==1?8:1;out.loop=loop_->GetValue();
        const int count=frames_->GetNumberRows();if(count<1 || count>256 || count%out.directions || count/out.directions>32 || steps_->GetNumberRows()<1 || steps_->GetNumberRows()>64)return false;
        for(int r=0;r<count;++r){int32_t v[6];for(int c=1;c<7;++c){long n;if(!frames_->GetCellValue(r,c).ToLong(&n) || n<0 || n>4096)return false;v[c-1]=int32_t(n);}
            auto name=frames_->GetCellValue(r,0).utf8_string();if(name.empty() || name.size()>128)return false;
            out.frames.push_back({name,v[0],v[1],v[2],v[3],v[4],v[5]});}
        for(int r=0;r<steps_->GetNumberRows();++r){long f,t;if(!steps_->GetCellValue(r,0).ToLong(&f) || !steps_->GetCellValue(r,1).ToLong(&t) || f<0 || f>=count/out.directions || t<1 || t>3600)return false;out.steps.push_back({unsigned(f),unsigned(t)});}
        return true;
    }
    void fill(const SpriteState& s)
    {
        if(frames_->GetNumberRows())frames_->DeleteRows(0,frames_->GetNumberRows());frames_->AppendRows(int(s.frames.size()));
        for(unsigned r=0;r<s.frames.size();++r){auto f=s.frames[r];frames_->SetCellValue(r,0,wxString::FromUTF8(f.name));int32_t v[]={f.x,f.y,f.w,f.h,f.px,f.py};for(int c=1;c<7;++c)frames_->SetCellValue(r,c,wxString::Format(wxS("%d"),v[c-1]));}
        if(steps_->GetNumberRows())steps_->DeleteRows(0,steps_->GetNumberRows());steps_->AppendRows(int(s.steps.size()));
        for(unsigned r=0;r<s.steps.size();++r){steps_->SetCellValue(r,0,wxString::Format(wxS("%u"),s.steps[r].frame));steps_->SetCellValue(r,1,wxString::Format(wxS("%u"),s.steps[r].ticks));}
        bank_directions_=s.directions;directions_->SetSelection(s.directions==8);loop_->SetValue(s.loop);canvas_->Refresh();
    }
    void switchDirections(unsigned requested)
    {
        directions_->SetSelection(bank_directions_==8);SpriteState s;if(!capture(s))return;
        unsigned count=unsigned(s.frames.size())/s.directions;
        if(requested==8 && s.directions==1){auto first=s.frames;for(unsigned d=1;d<8;++d)for(unsigned i=0;i<count;++i){auto f=first[i];f.name="direction"+std::to_string(d)+"-pose"+std::to_string(i);while(std::any_of(s.frames.begin(),s.frames.end(),[&](auto v){return v.name==f.name;}))f.name+="_";s.frames.push_back(f);}}
        else if(requested==1 && s.directions==8)s.frames.resize(count);
        s.directions=requested;fill(s);
    }
    bool exerciseControls(const wxString& image_path)
    {
        SpriteState original,edited;if(!capture(original) || original.steps.size()!=2 || original.frames.size()!=16)return false;
        switchDirections(1);if(!capture(edited) || edited.frames.size()!=2)return false;switchDirections(8);if(!capture(edited) || edited.frames.size()!=16)return false;fill(original);
        addPose();if(!capture(edited) || edited.frames.size()!=24)return false;
        frames_->SetGridCursor(2,0);removePose();if(!capture(edited) || edited.write()!=original.write())return false;
        steps_->SetGridCursor(0,0);moveStep(1);if(!capture(edited) || edited.steps[0].ticks!=original.steps[1].ticks)return false;
        moveStep(-1);if(!capture(edited) || edited.write()!=original.write())return false;
        for(int r=0;r<frames_->GetNumberRows();++r){frames_->SetCellValue(r,5,wxS("14"));frames_->SetCellValue(r,6,wxS("34"));}
        steps_->SetCellValue(0,1,wxS("0"));if(capture(edited))return false;steps_->SetCellValue(0,1,wxS("3"));
        frames_->SetGridCursor(0,0);Layout();
        wxBitmap bitmap(canvas_->GetClientSize());wxMemoryDC dc(bitmap);draw(dc);dc.SelectObject(wxNullBitmap);
        if(!bitmap.ConvertToImage().SaveFile(image_path,wxBITMAP_TYPE_PNG))return false;
        dc.SelectObject(bitmap);playback_=true;elapsed_=50;draw(dc);if(shown_!=1)return false;
        elapsed_=133;draw(dc);if(shown_!=1)return false;elapsed_=134;draw(dc);if(shown_!=0)return false;
        playback_=false;elapsed_=0;draw(dc);dc.SelectObject(wxNullBitmap);
        // The same click handler used by the preview must update grid pivots.
        setPivot(wxPoint(12+int(std::lround(14*scale_)),12+int(std::lround(34*scale_))));
        return capture(edited) && edited.frames[0].px==14 && edited.frames[0].py==34;
    }
    void addPose()
    {
        SpriteState s;if(!capture(s) || s.frames.size()/s.directions>=32)return;
        unsigned count=unsigned(s.frames.size())/s.directions;vector<SpriteFrame> frames;
        for(unsigned d=0;d<s.directions;++d){for(unsigned i=0;i<count;++i)frames.push_back(s.frames[d*count+i]);auto f=s.frames[d*count+count-1];f.name="direction"+std::to_string(d)+"-pose"+std::to_string(count);frames.push_back(f);}s.frames=frames;fill(s);
    }
    void removePose()
    {
        SpriteState s;if(!capture(s))return;unsigned count=unsigned(s.frames.size())/s.directions;
        auto row=frames_->GetGridCursorRow();if(count<=1 || row<0)return;unsigned removed=unsigned(row)%count;
        if(std::any_of(s.steps.begin(),s.steps.end(),[&](auto v){return v.frame==removed;})){wxMessageBox(wxS("Remove references to this pose from the timeline first."),wxS("Scenery timeline"),wxICON_INFORMATION,this);return;}
        vector<SpriteFrame> frames;for(unsigned i=0;i<s.frames.size();++i)if(i%count!=removed)frames.push_back(s.frames[i]);
        for(auto& step:s.steps)if(step.frame>removed)--step.frame;s.frames=frames;fill(s);
    }
    void moveStep(int delta)
    {
        int row=steps_->GetGridCursorRow(),other=row+delta;if(row<0 || other<0 || other>=steps_->GetNumberRows())return;
        for(int c=0;c<2;++c){auto text=steps_->GetCellValue(row,c);steps_->SetCellValue(row,c,steps_->GetCellValue(other,c));steps_->SetCellValue(other,c,text);}steps_->SetGridCursor(other,0);
    }
private:
    SpriteState state_;wxImage atlas_;wxGrid *frames_=nullptr,*steps_=nullptr;wxChoice* directions_=nullptr;wxCheckBox* loop_=nullptr;
    wxPanel* canvas_=nullptr;wxStaticText* status_=nullptr;wxSpinCtrl* view_=nullptr;wxTimer timer_;wxStopWatch clock_;bool playing_=false,playback_=false;uint64_t elapsed_=0;
    double scale_=1;int shown_=-1;unsigned bank_directions_=1;
    template<typename F>void button(wxBoxSizer* row,const char* label,F action){auto* b=new wxButton(this,wxID_ANY,wxString::FromUTF8(label));row->Add(b,0,wxRIGHT,4);b->Bind(wxEVT_BUTTON,[action](wxCommandEvent&){action();});}
    void paint()
    {
        wxAutoBufferedPaintDC dc(canvas_);draw(dc);
    }
    void draw(wxDC& dc)
    {
        dc.SetBackground(wxBrush(wxColour(40,40,44)));dc.Clear();SpriteState s;shown_=-1;
        if(!capture(s,false) || !atlas_.IsOk())return;
        unsigned count=unsigned(s.frames.size())/s.directions;
        unsigned row=playback_?s.pose((elapsed_+(playing_?uint64_t(clock_.Time()):0))*60/1000)+(unsigned(view_->GetValue())%s.directions)*count:unsigned(std::max(0,frames_->GetGridCursorRow()));
        if(row>=s.frames.size())return;auto f=s.frames[row];if(f.x<0 || f.y<0 || f.w<=0 || f.h<=0 || f.x+f.w>atlas_.GetWidth() || f.y+f.h>atlas_.GetHeight())return;
        shown_=int(row);auto size=canvas_->GetClientSize();scale_=std::min(4.0,std::min(double(size.x-30)/std::max(f.w,f.px+8),double(size.y-30)/std::max(f.h,f.py+8)));if(scale_<=0)return;
        auto image=atlas_.GetSubImage(wxRect(f.x,f.y,f.w,f.h)).Scale(std::max(1,int(f.w*scale_)),std::max(1,int(f.h*scale_)),wxIMAGE_QUALITY_NEAREST);
        for(int y=0;y<size.y;y+=12)for(int x=0;x<size.x;x+=12){dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour(((x+y)/12)%2?55:70,55,60)));dc.DrawRectangle(x,y,12,12);}
        dc.DrawBitmap(wxBitmap(image),12,12,true);dc.SetPen(wxPen(wxColour(255,110,80),2));int px=12+int(f.px*scale_),py=12+int(f.py*scale_);dc.DrawLine(px-8,py,px+8,py);dc.DrawLine(px,py-8,px,py+8);
        status_->SetLabel(wxString::Format(wxS("Frame %u | pivot %d, %d"),row,f.px,f.py));
    }
    void setPivot(wxPoint p)
    {
        if(playing_ || shown_<0 || scale_<=0)return;playback_=false;int x=int(std::lround((p.x-12)/scale_)),y=int(std::lround((p.y-12)/scale_));
        if(x<0 || x>512 || y<0 || y>512)return;
        frames_->SetGridCursor(shown_,0);
        frames_->SetCellValue(shown_,5,wxString::Format(wxS("%d"),x));frames_->SetCellValue(shown_,6,wxString::Format(wxS("%d"),y));canvas_->Refresh();
    }
};

bool spriteEditorIntegration(const wxString& directory)
{
    wxString folder,packed;
    if(!wxGetEnv(wxS("SSA_SPRITE_TEST_PROJECT"),&folder))return true;
    if(!wxGetEnv(wxS("SSA_SPRITE_TEST_ARCHIVE"),&packed))return false;
    unsigned count=0;
    for(const auto& source:{folder,packed})
    {
        auto model_path=wxFileName::CreateTempFileName(directory+wxS("/sprite-model-")),state_path=directory+wxS("/sprite-state.bin");wxString message;
        if(!run({wxS("sprite-editor-open"),source,wxS("--name"),wxS("definitions/object/prop.object.json"),wxS("--output"),model_path},message)){global::error=message.utf8_string();return false;}
        ZipArchive model;if(!model.open(model_path.utf8_string()))return false;
        auto* state=model.entryAtPath("state.bin");auto* atlas=model.entryAtPath("atlas.png");SpriteState data;
        if(!state || !atlas || !data.read(state->data()) || data.pose(0)!=0 || data.pose(3)!=1 || data.pose(8)!=0)return false;
        data.loop=false;if(data.pose(999999)!=1)return false;data.loop=true;
        wxMemoryInputStream stream(atlas->rawData(),atlas->size());wxImage image(stream,wxBITMAP_TYPE_PNG);if(!image.IsOk())return false;
        SpriteTimelineDialog dialog(maineditor::window(),data,image);
        if(!dialog.exerciseControls(directory+wxString::Format(wxS("/sprite-preview-%u.png"),count++)) || !dialog.capture(data))return false;
        const auto bytes=data.write();wxFile output(state_path,wxFile::write);
        if(!output.IsOpened() || output.Write(bytes.data(),bytes.size())!=bytes.size() || !output.Flush() || !output.Close())return false;
        if(!run({wxS("sprite-editor-save"),source,wxS("--source"),state_path},message)){global::error=message.utf8_string();return false;}
        // Reopen the real folder/archive and validate the newly saved state.
        if(!openProjectPath(source))return false;
        auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath("images/scenery/prop.png") || !manager()->closeArchive(archive))return false;
        model_path=wxFileName::CreateTempFileName(directory+wxS("/sprite-reopened-"));
        if(!run({wxS("sprite-editor-open"),source,wxS("--name"),wxS("definitions/object/prop.object.json"),wxS("--output"),model_path},message))return false;
        ZipArchive reopened;if(!reopened.open(model_path.utf8_string()))return false;
        auto* entry=reopened.entryAtPath("state.bin");SpriteState saved;
        if(!entry || !saved.read(entry->data()) || saved.frames[0].w!=36 || saved.frames[0].h!=34 || saved.frames[0].px!=18 || saved.frames[0].py!=34)return false;
        // An external edit is represented by the changed digest: stale Apply fails.
        if(run({wxS("sprite-editor-save"),source,wxS("--source"),state_path},message))return false;
    }
    wxFile report_file(directory+wxS("/sprite-editor-result.txt"),wxFile::write);
    return report_file.IsOpened() && report_file.Write(wxS("PASS: real frame/timeline grids, add/remove pose, reorder, bad ticks, pivot click/preview, loop/finish, folder/GRO save/reopen and stale-save rejection\n"));
}

void editScenery(wxWindow* window)
{
    const auto root=project(window,true);if(root.empty())return;
    auto* entry=maineditor::currentEntry();if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a scenery object definition first."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files {wxString model=wxFileName::CreateTempFileName(wxS("ssa-sprite-")),state=wxFileName::CreateTempFileName(wxS("ssa-timeline-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(files.model.empty() || files.state.empty() || !run({wxS("sprite-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    ZipArchive model;if(!model.open(files.model.utf8_string()))return;
    auto* state=model.entryAtPath("state.bin");auto* atlas=model.entryAtPath("atlas.png");SpriteState data;
    if(!state || !atlas || !data.read(state->data())){report(window,wxS("Invalid scenery editor snapshot."),true);return;}
    wxMemoryInputStream stream(atlas->rawData(),atlas->size());wxImage image(stream,wxBITMAP_TYPE_PNG);
    if(!image.IsOk()){report(window,wxS("Unable to preview the scenery atlas."),true);return;}
    SpriteTimelineDialog dialog(window,data,image);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(data))return;
    auto bytes=data.write();wxFile out(files.state,wxFile::write);if(!out.IsOpened() || out.Write(bytes.data(),bytes.size())!=bytes.size() || !out.Flush() || !out.Close()){report(window,wxS("Unable to save the timeline request."),true);return;}
    // Recheck saved buffers before closing/reopening the archive. Backend also
    // checks the complete logical source digest before recoverable publication.
    if(project(window,true)!=root)return;
    operate(window,root,{wxS("sprite-editor-save"),root,wxS("--source"),files.state});
}
}
