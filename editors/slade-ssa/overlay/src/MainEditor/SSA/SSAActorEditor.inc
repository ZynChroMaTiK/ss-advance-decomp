namespace
{
struct ActorTable
{
    string name;unsigned columns=0,limit=0;vector<vector<string>> rows;
};
struct ActorState
{
    vector<uint8_t> prefix;string kind;vector<ActorTable> tables;
    static vector<ActorTable> layout(const string& kind)
    {
        if(kind=="object")return {{"fields",2,5,{}}};
        if(kind=="enemy")return {{"fields",2,1,{}}};
        if(kind=="pickup")return {{"fields",2,1,{}}};
        return {};
    }
    bool read(const MemChunk& data)
    {
        if(data.size()<56 || data.size()>65536 || memcmp(data.data(),"SSAOED01",8))return false;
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
bool readActorModel(const wxString& path,ActorState& state,AudioChoices& choices)
{
    ZipArchive archive;if(!archive.open(path.utf8_string()))return false;auto* data=archive.entryAtPath("state.bin");
    if(!data || !state.read(data->data()))return false;choices.clear();
    for(const auto* name:{"sprites","animations"}){auto* entry=archive.entryAtPath(string(name)+".txt");if(!entry || entry->size()>4*1024*1024)return false;choices[name]=wxSplit(wxString::FromUTF8(entry->data().asString()),'\n');}return true;
}
bool writeActorRequest(const wxString& path,const ActorState& state)
{
    auto bytes=state.write();if(bytes.size()>65536)return false;wxFile out(path,wxFile::write);return out.IsOpened() && out.Write(bytes.data(),bytes.size())==bytes.size() && out.Flush() && out.Close();
}
class ActorEditorDialog final : public wxDialog
{
public:
    ActorEditorDialog(wxWindow* parent,const wxString& source,const ActorState& state,const AudioChoices& choices):
        wxDialog(parent,wxID_ANY,wxS("Scenery and original actors"),wxDefaultPosition,wxSize(960,760),wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER),source_(source),state_(state)
    {
        SetMinSize(wxSize(850,660));auto* root=new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this,wxID_ANY,wxS("Passive scenery supports no collision or a solid cylinder. Referencing maps determine placement and size limits.\n"
            "Sprite/animation artwork stays unchanged; use Scenery Timeline and Pivots to edit frames. Preview shows the first frame.\n"
            "Enemies bind original slots 5..16, with their original health. Pickups retain original amounts/effects.\n"
            "Validate compiles affected local maps. Actors keep original AI, attacks, bodies, artwork and schedules.")),0,wxALL|wxEXPAND,10);
        auto* tabs=new wxNotebook(this,wxID_ANY);
        for(unsigned i=0;i<state.tables.size();++i)
        {
            const auto& table=state.tables[i];auto* grid=new wxGrid(tabs,wxID_ANY);grids_.push_back(grid);grid->CreateGrid(int(table.rows.size()),table.columns);
            const vector<string> labels={"Property","Value"};
            for(unsigned c=0;c<table.columns;++c){grid->SetColLabelValue(c,wxString::FromUTF8(labels[c]));grid->SetColSize(c,i?220:c?590:210);}
            for(unsigned r=0;r<table.rows.size();++r)
            {
                const auto& row=table.rows[r];for(unsigned c=0;c<row.size();++c)grid->SetCellValue(r,c,wxString::FromUTF8(row[c]));grid->SetReadOnly(r,0);
                auto choice=[&](const wxArrayString& items){grid->SetCellEditor(r,1,new wxGridCellChoiceEditor(items,true));};
                if(row[0]=="sprite")choice(choices.at("sprites"));
                else if(row[0]=="animation"){auto items=choices.at("animations");items.Insert(wxEmptyString,0);choice(items);}
                else if(row[0]=="shape")choice({wxS("none"),wxS("cylinder")});
                else if(row[0]=="baseType"){wxArrayString ids;for(unsigned n=0;n<64;++n)if(state.kind=="enemy"?(n>=5 && n<=16):((n>=26 && n<=44 && n!=30)||(n>=46 && n<=48)||(n>=54 && n<=62)))ids.Add(wxString::Format(wxS("%u"),n));choice(ids);}

            }
            grid->Bind(wxEVT_GRID_CELL_CHANGED,[this](wxGridEvent& e){image_=wxImage();canvas_->Refresh();e.Skip();});tabs->AddPage(grid,wxS("Settings"));
        }
        root->Add(tabs,1,wxALL|wxEXPAND,10);canvas_=new wxPanel(this,wxID_ANY,wxDefaultPosition,wxSize(512,270));canvas_->SetMinSize(wxSize(512,270));canvas_->SetBackgroundStyle(wxBG_STYLE_PAINT);root->Add(canvas_,0,wxALL|wxEXPAND,10);
        canvas_->Bind(wxEVT_PAINT,[this](wxPaintEvent&){wxAutoBufferedPaintDC dc(canvas_);dc.SetBackground(wxBrush(wxColour(32,32,32)));dc.Clear();if(image_.IsOk()){double scale=std::min(1.0,250.0/image_.GetHeight());int w=int(image_.GetWidth()*scale),h=int(image_.GetHeight()*scale);dc.DrawBitmap(wxBitmap(image_.Scale(w,h,wxIMAGE_QUALITY_NEAREST)),(canvas_->GetClientSize().x-w)/2,(canvas_->GetClientSize().y-h)/2,true);}});
        auto* bottom=new wxBoxSizer(wxHORIZONTAL);auto* validate=new wxButton(this,wxID_ANY,wxS("Validate changes"));auto* preview=new wxButton(this,wxID_ANY,wxS("Preview scenery"));bottom->Add(validate,0,wxRIGHT,8);bottom->Add(preview);preview->Enable(state.kind=="object");bottom->AddStretchSpacer();bottom->Add(CreateButtonSizer(wxOK|wxCANCEL));FindWindow(wxID_OK)->SetLabel(wxS("Apply to mod"));root->Add(bottom,0,wxALL|wxEXPAND,10);SetSizer(root);
        validate->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;bool ok=check(message);report(this,message,!ok);});preview->Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(!check(message,true))report(this,message,true);});
        Bind(wxEVT_BUTTON,[this](wxCommandEvent&){wxString message;if(check(message))EndModal(wxID_OK);else report(this,message,true);},wxID_OK);
    }
    bool capture(ActorState& out)
    {
        out=state_;for(unsigned i=0;i<grids_.size();++i){auto* grid=grids_[i];grid->SaveEditControlValue();auto& table=out.tables[i];if(grid->GetNumberRows()!=int(table.rows.size()))return false;
            for(unsigned r=0;r<table.rows.size();++r)for(unsigned c=0;c<table.columns;++c){auto text=grid->GetCellValue(r,c).utf8_string();if(text.size()>1024 || text.find('\0')!=string::npos || (!c && text!=table.rows[r][c]))return false;table.rows[r][c]=text;}}
        return out.write().size()<=65536;
    }
    bool check(wxString& message,bool preview=false)
    {
        ActorState current;if(!capture(current)){message=wxS("Invalid settings table.");return false;}
        struct Files{wxString input=wxFileName::CreateTempFileName(wxS("ssa-actor-check-")),output=wxFileName::CreateTempFileName(wxS("ssa-actor-preview-"));~Files(){wxRemoveFile(input);wxRemoveFile(output);}} files;
        if(!writeActorRequest(files.input,current))return false;vector<wxString> args={preview?wxS("actor-editor-preview"):wxS("actor-editor-check"),source_,wxS("--source"),files.input};if(preview)args.insert(args.end(),{wxS("--output"),files.output});
        wxWindowDisabler guard;if(!run(args,message))return false;
        if(preview){ZipArchive archive;if(!archive.open(files.output.utf8_string()))return false;auto* entry=archive.entryAtPath("preview.png");if(!entry)return false;wxMemoryInputStream stream(entry->rawData(),entry->size());wxImage image(stream,wxBITMAP_TYPE_PNG);if(!image.IsOk() || image.GetWidth()<8 || image.GetWidth()>512 || image.GetHeight()<8 || image.GetHeight()>512)return false;image_=image;canvas_->Refresh();}return true;
    }
    bool exercise(const wxString& screenshot)
    {
        wxString message;
        if(state_.kind=="object"){
            grids_[0]->SetCellValue(2,1,wxS("box"));if(check(message))return false;grids_[0]->SetCellValue(2,1,wxS("cylinder"));
            grids_[0]->SetCellValue(3,1,wxS("33"));if(check(message))return false;grids_[0]->SetCellValue(3,1,wxS("24"));grids_[0]->SetCellValue(4,1,wxS("96"));
        }else{
            grids_[0]->SetCellValue(0,1,wxS("0"));if(check(message))return false;grids_[0]->SetCellValue(0,1,state_.kind=="enemy"?wxS("6"):wxS("27"));
        }
        if(!check(message,state_.kind=="object")){global::error=message.utf8_string();return false;}return state_.kind!="object" || image_.SaveFile(screenshot,wxBITMAP_TYPE_PNG);
    }

private:
    wxString source_;ActorState state_;vector<wxGrid*> grids_;wxPanel* canvas_=nullptr;wxImage image_;
};
void editActor(wxWindow* window)
{
    auto root=project(window,true);if(root.empty())return;auto* entry=maineditor::currentEntry();if(!entry || entry->parent()!=maineditor::currentArchive()){report(window,wxS("Select a registered scenery, enemy or pickup definition."),true);return;}
    auto path=entry->path(true);if(!path.empty() && path[0]=='/')path.erase(0,1);
    struct Files{wxString model=wxFileName::CreateTempFileName(wxS("ssa-actor-model-")),state=wxFileName::CreateTempFileName(wxS("ssa-actor-state-"));~Files(){wxRemoveFile(model);wxRemoveFile(state);}} files;
    wxString message;if(!run({wxS("actor-editor-open"),root,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),files.model},message)){report(window,message,true);return;}
    ActorState state;AudioChoices choices;if(!readActorModel(files.model,state,choices)){report(window,wxS("Invalid actor snapshot."),true);return;}ActorEditorDialog dialog(window,root,state,choices);if(dialog.ShowModal()!=wxID_OK || !dialog.capture(state))return;
    if(!writeActorRequest(files.state,state)){report(window,wxS("Unable to write actor settings."),true);return;}if(project(window,true)!=root)return;operate(window,root,{wxS("actor-editor-save"),root,wxS("--source"),files.state});
}
bool actorEditorIntegration(const wxString& directory)
{
    wxString folder,packed;if(!wxGetEnv(wxS("SSA_ACTOR_TEST_PROJECT"),&folder))return true;if(!wxGetEnv(wxS("SSA_ACTOR_TEST_ARCHIVE"),&packed))return false;unsigned index=0;
    for(const auto& source:{folder,packed})for(const auto* path:{"definitions/object/prop.object.json","definitions/enemy/guard.enemy.json","definitions/pickup/supply.pickup.json"})
    {
        auto model=wxFileName::CreateTempFileName(directory+wxS("/actor-model-")),request=directory+wxS("/actor-state.bin");wxString message;
        auto fail=[&](const char* step){wxFile f(directory+wxS("/actor-editor-result.txt"),wxFile::write);if(f.IsOpened())f.Write(wxS("FAIL: ")+wxString::FromUTF8(step)+wxS("\n")+source+wxS("\n")+message+wxS("\n")+wxString::FromUTF8(global::error));return false;};
        if(!run({wxS("actor-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message))return fail("open/save");
        ActorState state;AudioChoices choices;if(!readActorModel(model,state,choices))return fail("model");ActorEditorDialog dialog(maineditor::window(),source,state,choices);
        if(!dialog.exercise(directory+wxString::Format(wxS("/actor-preview-%u.png"),index++)) || !dialog.capture(state) || !writeActorRequest(request,state))return fail("controls");auto expected=state.tables;
        if(!run({wxS("actor-editor-save"),source,wxS("--source"),request},message))return fail("open/save");
        if(!openProjectPath(source))return fail("open project");auto* archive=maineditor::currentArchive();if(!archive || !archive->entryAtPath(path) || !manager()->closeArchive(archive))return fail("reopen archive");
        if(run({wxS("actor-editor-save"),source,wxS("--source"),request},message))return fail("stale accepted");
        model=wxFileName::CreateTempFileName(directory+wxS("/actor-reopened-"));
        if(!run({wxS("actor-editor-open"),source,wxS("--name"),wxString::FromUTF8(path),wxS("--output"),model},message) || !readActorModel(model,state,choices))return fail("reopen model");
        for(unsigned i=0;i<expected.size();++i)if(expected[i].rows!=state.tables[i].rows)return fail("saved values");
    }
    wxFile result(directory+wxS("/actor-editor-result.txt"),wxFile::write);return result.IsOpened() && result.Write(wxS("PASS: scenery/enemy/pickup controls, compiled preview, collision/profile/actor-slot rejection, folder/GRO save/reopen and stale rejection\n"));
}
}
