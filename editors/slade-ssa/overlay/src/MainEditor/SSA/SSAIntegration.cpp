// SLADE SSA integration. GPL-2.0-or-later, like upstream SLADE.
#include "Main.h"
#include "SSAIntegration.h"
#include "SSAFeatures.h"
#include "SSAFlatMap.h"
#include "SSAIdentity.h"
#include "App.h"
#include "Archive/Archive.h"
#include "Archive/ArchiveManager.h"
#include "Archive/Formats/ZipArchive.h"
#include "SSAZipSafetyTests.h"
#include "Graphics/Graphics.h"
#include "Game/Configuration.h"
#include "Graphics/SImage/SImage.h"
#include "Graphics/SImage/SIFormat.h"
#include "MainEditor/MainEditor.h"
#include "MainEditor/UI/MainWindow.h"
#include "MainEditor/UI/ArchiveManagerPanel.h"
#include "MainEditor/UI/EntryPanel/EntryPanel.h"
#include "MainEditor/UI/EntryPanel/GfxEntryPanel.h"
#include "MapEditor/MapEditor.h"
#include "MapEditor/MapEditContext.h"
#include "MapEditor/UI/MapEditorWindow.h"
#include "MapEditor/Edit/Edit2D.h"
#include "MapEditor/Edit/LineDraw.h"
#include "General/UndoRedo.h"
#include "SLADEMap/MapObject/MapVertex.h"
#include "SLADEMap/MapObject/MapSector.h"
#include <wx/choicdlg.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/numdlg.h>
#include <wx/process.h>
#include <wx/txtstrm.h>
#include <wx/textdlg.h>
#include <wx/utils.h>
#include <wx/grid.h>
#include <wx/notebook.h>
#include <wx/dcbuffer.h>
#include <wx/checkbox.h>
#include <wx/combobox.h>
#include <wx/spinctrl.h>
#include <wx/mstream.h>
#include <wx/stopwatch.h>
#include <cmath>
#include <zlib.h>

namespace slade::ssa
{
namespace
{
bool self_testing = false;
bool maskPolicy(const MemChunk& data, bool& masked, std::vector<uint8_t>* original_palette = nullptr)
{
    if (data.size() < 45 || data.size() > 32 * 1024 * 1024) return false;
    const uint8_t signature[]{137,80,78,71,13,10,26,10};
    if (memcmp(data.data(), signature, 8) != 0) return false;
    auto read32 = [](const uint8_t* p) -> uint32_t {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    };
    masked = false;
    bool palette = false, idat = false;
    for (size_t pos = 8; pos + 12 <= data.size();)
    {
        const auto* p = data.data() + pos;
        const size_t size = read32(p);
        if (size > data.size() - pos - 12) return false;
        if (read32(p + 8 + size) != crc32(0, p + 4, static_cast<uInt>(size + 4))) return false;
        if (pos == 8 && (memcmp(p + 4,"IHDR",4) || size != 13 || p[16] != 8 || p[17] != 3 || p[18] || p[19] || p[20])) return false;
        if (!memcmp(p + 4,"PLTE",4))
        {
            if (palette || idat || size != 768) return false;
            palette = true;
            if (original_palette) original_palette->assign(p + 8, p + 8 + size);
        }
        if (!memcmp(p + 4,"tRNS",4))
        {
            if (masked || !palette || idat || size < 1 || size > 256 || p[8] != 0) return false;
            for (size_t i = 1; i < size; ++i) if (p[8 + i] != 255) return false;
            masked = true;
        }
        if (!memcmp(p + 4,"acTL",4) || !memcmp(p + 4,"fcTL",4) || !memcmp(p + 4,"fdAT",4)) return false;
        if (!memcmp(p + 4,"IDAT",4)) { if (!palette) return false; idat = true; }
        pos += size + 12;
        if (!memcmp(p + 4,"IEND",4)) return size == 0 && idat && pos == data.size();
    }
    return false;
}
void report(wxWindow* parent, const wxString& text, bool error = false)
{
    wxDialog dialog(parent, wxID_ANY, error ? wxS("SSA validation / operation failed") : wxS("SLADE SSA"),
                    wxDefaultPosition, wxSize(800, 540), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    auto* output = new wxTextCtrl(&dialog, wxID_ANY, text, wxDefaultPosition, wxDefaultSize,
                                 wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
    sizer->Add(output, 1, wxEXPAND | wxALL, 10);
    sizer->Add(dialog.CreateButtonSizer(wxOK), 0, wxALIGN_RIGHT | wxALL, 10);
    dialog.SetSizer(sizer);
    dialog.ShowModal();
}

bool run(const std::vector<wxString>& arguments, wxString& result)
{
    wxString python;
    if (!wxGetEnv(wxS("SSA_PYTHON"), &python) || python.empty())
        python = wxS("python");
    const auto script = wxString::FromUTF8(app::path("ssa/ssa_tool.py", app::Dir::Executable));
    if (!wxFileExists(script))
    {
        result = wxS("Missing SSA backend. Build/package the variant with scripts/build-slade-ssa.ps1.");
        return false;
    }
    // Argument vector, never a shell command: project paths cannot become code.
    std::vector<wxString> values{ python, wxS("-X"), wxS("utf8"), script };
    values.insert(values.end(), arguments.begin(), arguments.end());
    std::vector<const wxChar*> argv;
    for (const auto& value : values)
        argv.push_back(value.wc_str());
    argv.push_back(nullptr);
    wxProcess process;
    process.Redirect();
    const long status = wxExecute(argv.data(), wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE, &process);
    result.clear();
    // wxExecute's synchronous path drains redirected pipes into temporary
    // buffers while waiting. Read both buffers after the process exits.
    for (auto* stream : {process.GetInputStream(), process.GetErrorStream()})
    {
        if (!stream) continue;
        stream->Reset();
        wxTextInputStream text(*stream, wxS(" \t"), wxConvUTF8);
        while (stream->IsOk() && !stream->Eof())
            result += text.ReadLine() + wxS("\n");
    }
    if (status == -1)
        result += wxS("Cannot start Python. Set SSA_PYTHON to the Python 3 executable or use launch-slade-ssa.ps1.\n");
    return status == 0;
}

ArchiveManagerPanel* manager()
{
    return maineditor::window()->archiveManagerPanel();
}

bool unsavedEntries(wxWindow* window, Archive* archive)
{
    if (auto* panel = dynamic_cast<EntryPanel*>(window))
        if (panel->entry() && panel->entry()->parent() == archive && panel->isModified()) return true;
    for (auto* child : window->GetChildren())
        if (unsavedEntries(child, archive)) return true;
    return false;
}

wxString project(wxWindow* parent, bool allow_archive = false)
{
    auto* archive = maineditor::currentArchive();
    const bool saved_mod = archive && allow_archive && (wxFileName(wxString::FromUTF8(archive->filename())).GetExt().CmpNoCase(wxS("gro")) == 0 || wxFileName(wxString::FromUTF8(archive->filename())).GetExt().CmpNoCase(wxS("ssm")) == 0);
    if (!archive || (archive->formatId() != "folder" && !saved_mod) || !archive->entryAtPath("mod.json"))
    {
        if (allow_archive) { report(parent, wxS("Open a saved .gro or an SSA mod folder first."), true); return {}; }
        report(parent, wxS("Open an SSA mod directory first using SSA > Open Mod Folder.\n"
                          "Authoring operations use mod folders. Import a .gro archive to add new assets."), true);
        return {};
    }
    if (mapeditor::windowCreated() && mapeditor::editContext().map().isModified())
    {
        report(parent, wxS("Save the open map before running an SSA mod operation."), true);
        return {};
    }
    if (!manager()->saveArchive(archive))
        return {};
    if (unsavedEntries(maineditor::window(), archive))
    {
        report(parent, wxS("An entry still has unsaved changes. Correct its save error or save/revert it before continuing."), true);
        return {};
    }
    return wxString::FromUTF8(archive->filename());
}

class LooseResources final : public ZipArchive
{
public:
    void seal() { setModified(false);read_only_=true; }
    bool write(MemChunk&,bool) override { return false; }
    bool write(string_view,bool) override { return false; }
};
shared_ptr<Archive> loose_resources;
void loadResources(Archive* archive)
{
    if(loose_resources){app::archiveManager().closeArchive(loose_resources.get());loose_resources.reset();}
    if(auto* directory=archive->dirAtPath("resources");directory && directory->entry("PLAYPAL"))
    {
        auto view=std::make_shared<LooseResources>();const auto prefix=directory->path();
        view->setFilename(archive->filename()+" [generated editor resources]");
        for(const auto& entry:directory->allEntries())
        {
            const auto path=entry->path().substr(prefix.size());
            auto copy=std::make_shared<ArchiveEntry>(entry->name());
            if(!copy->importMemChunk(entry->data()))return;
            view->Archive::addEntry(copy,0xFFFFFFFF,view->createDir(path).get());
            EntryType::detectEntryType(*copy);copy->setState(ArchiveEntry::State::Unmodified);
        }
        view->seal();loose_resources=view;app::archiveManager().addArchive(view);
    }
    else if(auto* entry=archive->entryAtPath("resources.zip"))
    {
        // Legacy editable mods remain readable; no new nested archive is written.
        loose_resources=app::archiveManager().openArchive(entry,true,true);
        if(loose_resources)app::archiveManager().setArchiveResource(loose_resources.get(),true);
    }
}
void reopen(const wxString& root)
{
    auto archive=app::archiveManager().openDirArchive(root.utf8_string());
    if(archive){loadResources(archive.get());maineditor::openArchiveTab(archive.get());}
}

void operate(wxWindow* parent, const wxString& root, std::vector<wxString> args)
{
    // Close the saved directory view before file mutations; no stale in-memory
    // manifest may overwrite the backend's registered additions on a later save.
    auto* archive = maineditor::currentArchive();
    if(loose_resources){app::archiveManager().closeArchive(loose_resources.get());loose_resources.reset();}
    if (archive && !manager()->closeArchive(archive))
        return;
    wxString output;
    const bool ok = run(args, output);
    openProjectPath(root);
    if (ok && (args[0] == wxS("add") || args[0] == wxS("image") || args[0] == wxS("map")))
    {
        auto* opened = maineditor::currentArchive();
        auto path = output.BeforeFirst('\n');
        path.Trim();
        if (opened)
            if (auto* entry = opened->entryAtPath(path.utf8_string()))
                manager()->openEntryTab(entry);
    }
    else
        report(parent, output, !ok);
}

void u32(std::vector<uint8_t>& output, uint32_t v)
{
    output.push_back(v >> 24); output.push_back(v >> 16);
    output.push_back(v >> 8); output.push_back(v);
}

void chunk(std::vector<uint8_t>& output, const char* kind, const std::vector<uint8_t>& data)
{
    u32(output, static_cast<uint32_t>(data.size()));
    const auto begin = output.size();
    output.insert(output.end(), kind, kind + 4);
    output.insert(output.end(), data.begin(), data.end());
    u32(output, static_cast<uint32_t>(crc32(0, output.data() + begin, static_cast<uInt>(data.size() + 4))));
}
wxString originalSelection(wxWindow* parent)
{
    wxArrayString choices;
    for (const auto* label : {"All original graphics", "Walls - both chapters", "Walls - Egypt", "Walls - Rome",
                             "World sprites", "Weapon and HUD sprites", "Skies", "Menus, fonts and story artwork", "Floor, ceiling and water decals"})
        choices.Add(wxString::FromUTF8(label));
    wxSingleChoiceDialog choice(parent, wxS("Choose the original artwork to import."), wxS("Import Original Assets"), choices);
    if (choice.ShowModal() != wxID_OK) return {};
    const wxString selections[]{wxS("all"),wxS("walls"),wxS("egypt"),wxS("rome"),wxS("actors"),wxS("sprites"),wxS("skies"),wxS("presentation"),wxS("decals")};
    return selections[choice.GetSelection()];
}
}

#include "SSASpriteEditor.inc"
#include "SSAMaterialEditor.inc"
#include "SSAAudioEditor.inc"
#include "SSAFamilyEditor.inc"
#include "SSAStoryEditor.inc"
#include "SSAEntryEditor.inc"
#include "SSAActorEditor.inc"
#include "SSAAtlasEditor.inc"
#include "SSAControlEditor.inc"
#include "SSAEncounterEditor.inc"
#include "SSAGraphicsEditor.inc"
#include "SSAExitEditor.inc"
#include "SSAPackageEditor.inc"
#include "SSAArenaEditor.inc"
#include "SSAProfileEditor.inc"
#include "SSADeclarationEditor.inc"

bool openProjectPath(const wxString& path)
{
    if ((wxFileName(path).GetExt().CmpNoCase(wxS("gro")) == 0 || wxFileName(path).GetExt().CmpNoCase(wxS("ssm")) == 0) && wxFileExists(path))
    {
        auto archive = app::archiveManager().openArchive(path.utf8_string());
        if (archive)
        {
            loadResources(archive.get());
            maineditor::openArchiveTab(archive.get());
        }
        return true;
    }
    if (!wxFileExists(path + wxS("/mod.json"))) return false;
    reopen(path);
    return true;
}

void installMenu(wxWindow* window, wxMenuBar* bar)
{
    auto* menu = new wxMenu;
    auto action = [&](const wxString& label, auto callback) {
        const int id = wxWindow::NewControlId();
        menu->Append(id, label);
        window->Bind(wxEVT_MENU, callback, id);
    };
    action(wxS("New Build Profile..."), [window](wxCommandEvent&) { editProfile(window,true); });
    action(wxS("Edit Build Profile..."), [window](wxCommandEvent&) { editProfile(window,false); });
    action(wxS("Package Dependencies and Overrides..."), [window](wxCommandEvent&) { editDeclarations(window); });
    action(wxS("Arena Settings..."), [window](wxCommandEvent&) { editArena(window); });
    action(wxS("Compile Arena Preview..."), [window](wxCommandEvent&) { compileArena(window); });
    action(wxS("Export Arena Mod..."), [window](wxCommandEvent&) { compileArena(window,true); });
    action(wxS("Play Arena..."), [window](wxCommandEvent&) { playArena(window); });
    action(wxS("Package Settings..."), [window](wxCommandEvent&) { editPackage(window); });
    action(wxS("Map Exit Binding..."), [window](wxCommandEvent&) { editExit(window); });
    action(wxS("Original Graphics Bindings..."), [window](wxCommandEvent&) { editGraphics(window); });
    action(wxS("Events and Encounter Conditions..."), [window](wxCommandEvent&) { editEncounters(window); });
    action(wxS("Map Movers, Switches and Teleports..."), [window](wxCommandEvent&) { editControls(window); });
    action(wxS("Scenery Atlas Source..."), [window](wxCommandEvent&) { editAtlas(window); });
    action(wxS("Scenery and Original Actors..."), [window](wxCommandEvent&) { editActor(window); });
    action(wxS("Sky and Map Entry Settings..."), [window](wxCommandEvent&) { editEntry(window); });
    action(wxS("Campaign and Story Panels..."), [window](wxCommandEvent&) { editStory(window); });
    action(wxS("Texture Family Bindings..."), [window](wxCommandEvent&) { editFamily(window); });
    action(wxS("Audio Settings and Bindings..."), [window](wxCommandEvent&) { editAudio(window); });
    action(wxS("Wall and Fence Material..."), [window](wxCommandEvent&) { editMaterial(window); });
    action(wxS("Scenery Timeline and Pivots..."), [window](wxCommandEvent&) { editScenery(window); });
    action(wxS("New Mod..."), [window](wxCommandEvent&) {
        wxArrayString templates; templates.Add(wxS("Basic workspace")); templates.Add(wxS("Original asset replacements"));
        wxSingleChoiceDialog choice(window, wxS("Choose starting content. Both templates use the same editable .gro format."), wxS("New Mod"), templates);
        if (choice.ShowModal() != wxID_OK) return;
        wxString selection,rom_path;
        if (choice.GetSelection()==1)
        {
            selection=originalSelection(window);if(selection.empty())return;
            wxFileDialog rom(window, wxS("Select your original SSA ROM"), {}, {}, wxS("GBA ROM (*.gba)|*.gba"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
            if(rom.ShowModal()!=wxID_OK)return;rom_path=rom.GetPath();
        }
        const auto name = wxGetTextFromUser(wxS("Package ID (lowercase, digits, underscores or hyphens)"), wxS("New SSA Mod"), wxS("mymod"), window);
        if (name.empty()) return;
        wxDirDialog dlg(window, wxS("Choose an empty mod directory"), {}, wxDD_DEFAULT_STYLE);
        if (dlg.ShowModal() != wxID_OK) return;
        wxString output;
        std::vector<wxString> args{selection.empty()?wxS("init"):wxS("base-graphics-project"),dlg.GetPath(),wxS("--name"),name};
        if(!selection.empty())args.insert(args.end(),{wxS("--rom"),rom_path,wxS("--graphics-select"),selection});
        if (run(args, output)) reopen(dlg.GetPath());
        else report(window, output, true);
    });
    action(wxS("Open Mod File..."), [window](wxCommandEvent&) {
        wxFileDialog dlg(window, wxS("Open editable SSA mod"), {}, {}, wxS("SSA mod (*.gro)|*.gro|Legacy SSA mod (*.ssm)|*.ssm"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (dlg.ShowModal() == wxID_OK) openProjectPath(dlg.GetPath());
    });
    action(wxS("Open Mod Folder..."), [window](wxCommandEvent&) {
        wxDirDialog dlg(window, wxS("Open SSA mod directory"), {}, wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
        if (dlg.ShowModal() == wxID_OK)
        {
            if (wxFileExists(dlg.GetPath() + wxS("/mod.json"))) reopen(dlg.GetPath());
            else report(window, wxS("This directory has no mod.json."), true);
        }
    });
    action(wxS("Import Original Assets..."), [window](wxCommandEvent&) {
        const auto root=project(window,true);if(root.empty())return;
        const auto selection=originalSelection(window);if(selection.empty())return;
        wxFileDialog rom(window, wxS("Select your original SSA ROM"), {}, {}, wxS("GBA ROM (*.gba)|*.gba"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (rom.ShowModal() != wxID_OK) return;
        wxArrayString modes;modes.Add(wxS("Editing references"));modes.Add(wxS("Replacement targets"));
        wxSingleChoiceDialog mode(window, wxS("References add editable images without changing gameplay. Replacement targets apply to original assets. Existing edits are kept."), wxS("Import Original Assets"), modes);
        if(mode.ShowModal()!=wxID_OK)return;
        operate(window,root,{wxS("import-original-assets"),root,wxS("--rom"),rom.GetPath(),wxS("--graphics-select"),selection,
            wxS("--import-mode"),mode.GetSelection()==0?wxS("references"):wxS("replacements")});
    });
    action(wxS("Import Original Map..."), [window](wxCommandEvent&) {
        wxFileDialog rom(window, wxS("Select your original SSA ROM"), {}, {}, wxS("GBA ROM (*.gba)|*.gba"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (rom.ShowModal() != wxID_OK) return;
        wxArrayString maps;
        for (int i=0;i<16;++i) maps.Add(wxString::Format(wxS("%02d - %s / %s"),i,
            i<12?wxS("Campaign"):wxS("Arena"),(i<6 || i==12 || i==13)?wxS("Egypt"):wxS("Rome")));
        wxSingleChoiceDialog choose(window, wxS("Select an original map to import into a new mod folder. Next, choose an editable sector draft or a map preview adaptation. Both include an import report."), wxS("Import Original Map"), maps);
        if (choose.ShowModal()!=wxID_OK) return;
        wxArrayString modes;modes.Add(wxS("Map preview adaptation"));modes.Add(wxS("Geometry draft"));
        wxSingleChoiceDialog mode(window,wxS("Adaptation creates a sector-tree map preview with supported untriggered enemies and pickups. Doors stay open; scripts, hazards and progression require manual authoring. Geometry draft retains the original sector layout. Both modes produce a detailed report and preserve original artwork/palette."),wxS("Original Map Conversion"),modes);
        if(mode.ShowModal()!=wxID_OK)return;
        const auto name=wxGetTextFromUser(wxS("New package and folder name"),wxS("Import Original Map"),wxS("original_import"),window);
        if (name.empty()) return;
        wxDirDialog parent(window,wxS("Choose parent directory for the new mod folder"),{},wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
        if (parent.ShowModal()!=wxID_OK) return;
        const auto target=parent.GetPath()+wxS("/")+name;
        wxString output;
        const bool ok=run({wxS("import-original-map"),target,wxS("--name"),name,wxS("--rom"),rom.GetPath(),
            wxS("--original-map"),wxString::Format(wxS("%d"),choose.GetSelection()),wxS("--map-conversion"),mode.GetSelection()==0?wxS("adapted"):wxS("draft")},output);
        report(window,output,!ok);
        if (ok) reopen(target);
    });
    action(wxS("Import Mod ZIP..."), [window](wxCommandEvent&) {
        wxFileDialog source(window, wxS("Import editable SSA mod"), {}, {}, wxS("SSA mod (*.gro)|*.gro|Legacy source (*.ssm;*.ssaproj)|*.ssm;*.ssaproj"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (source.ShowModal() != wxID_OK) return;
        wxDirDialog target(window, wxS("Choose an empty destination directory"));
        if (target.ShowModal() != wxID_OK) return;
        wxString output;
        if (run({wxS("unpack"), target.GetPath(), wxS("--source"), source.GetPath()}, output)) reopen(target.GetPath());
        else report(window, output, true);
    });
    action(wxS("Recover Interrupted Mod..."), [window](wxCommandEvent&) {
        wxDirDialog target(window, wxS("Choose the mod to recover"));
        if (target.ShowModal() != wxID_OK) return;
        // Recovery requires a closed project so a stale editor buffer cannot overwrite it.
        if (app::archiveManager().getArchive(target.GetPath().utf8_string()))
        { report(window, wxS("Close this mod before recovery."), true); return; }
        wxString output;
        const bool ok = run({wxS("recover"), target.GetPath()}, output);
        report(window, output, !ok);
        if (ok) reopen(target.GetPath());
    });
    menu->AppendSeparator();
    action(wxS("New Map..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        const auto name = wxGetTextFromUser(wxS("Map name"), wxS("New SSA Map"), wxS("level01"), window);
        if (!name.empty()) operate(window, root, {wxS("map"), root, wxS("--name"), name});
    });
    action(wxS("New Definition..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        wxString output;
        if (!run({wxS("supported-catalog")}, output)) { report(window, output, true); return; }
        auto kinds = wxSplit(output.Trim(), '\n');
        for (auto& kind : kinds) kind.Trim();
        wxSingleChoiceDialog choose(window, wxS("Choose a supported asset type. Configure its references before compiling. Use New Map for geometry and Apply Edited Shared Palette for palette changes."), wxS("New SSA Definition"), kinds);
        if (choose.ShowModal() != wxID_OK) return;
        const auto name = wxGetTextFromUser(wxS("Asset name"), wxS("New SSA Definition"), wxS("untitled"), window);
        if (!name.empty()) operate(window, root, {wxS("add"), root, wxS("--kind"), choose.GetStringSelection(), wxS("--name"), name});
    });
    action(wxS("New Indexed Image..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        const auto name = wxGetTextFromUser(wxS("Image name"), wxS("New SSA Image"), wxS("sprite"), window);
        if (name.empty()) return;
        const long width = wxGetNumberFromUser({}, wxS("Width"), wxS("Image dimensions"), 32, 1, 4096, window);
        if (width == -1) return;
        const long height = wxGetNumberFromUser({}, wxS("Height"), wxS("Image dimensions"), 32, 1, 4096, window);
        if (height == -1) return;
        const int mask = wxMessageBox(wxS("Use transparent palette index 0?\nYes: masked sprite/fence. No: opaque texture."), wxS("SSA image transparency"), wxYES_NO | wxCANCEL, window);
        if (mask == wxCANCEL) return;
        std::vector<wxString> args{wxS("image"), root, wxS("--name"), name, wxS("--width"), wxString::Format(wxS("%ld"), width), wxS("--height"), wxString::Format(wxS("%ld"), height)};
        if (mask == wxYES) args.push_back(wxS("--masked"));
        operate(window, root, args);
    });
    action(wxS("Refresh Map Resources"), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (!root.empty()) operate(window, root, {wxS("resources"), root});
    });
    action(wxS("Choose Map Texture Resources..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        wxString output;
        if (!run({wxS("families"), root}, output)) { report(window, output, true); return; }
        auto families = wxSplit(output.Trim(), '\n');
        for (auto& family : families) family.Trim();
        wxSingleChoiceDialog choose(window, wxS("Choose the family selected by the map you are editing."), wxS("Map texture resources"), families);
        if (choose.ShowModal() == wxID_OK)
            operate(window, root, {wxS("resources"), root, wxS("--family"), choose.GetStringSelection()});
    });
    action(wxS("Apply Edited Shared Palette..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        if (wxMessageBox(wxS("Apply palettes/main.pal to every mod image while preserving pixel indices?\n"
                            "A source backup will be written beside the mod first."), wxS("Shared palette migration"),
                         wxYES_NO | wxICON_QUESTION, window) == wxYES)
            operate(window, root, {wxS("palette"), root});
    });
    action(wxS("Validate Mod"), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        wxString output;
        const bool ok = run({wxS("validate"), root}, output);
        report(window, output, !ok);
    });
    action(wxS("Compile Map Preview..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        wxString output;
        if (!run({wxS("maps"), root}, output)) { report(window, output, true); return; }
        output.Trim();
        if (output.empty()) { report(window, wxS("Create a map first."), true); return; }
        auto maps = wxSplit(output, '\n');
        for (auto& map : maps) map.Trim();
        wxSingleChoiceDialog choose(window, wxS("Choose a static map with connected sectors, opaque walls and one player start."), wxS("Compile Map Preview"), maps);
        if (choose.ShowModal() != wxID_OK) return;
        wxFileDialog target(window, wxS("Save development preview outside the mod"), {}, wxS("map-preview.zip"), wxS("SSA map preview (*.zip)|*.zip"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (target.ShowModal() != wxID_OK) return;
        const bool ok = run({wxS("compile-map"), root, wxS("--map-id"), choose.GetStringSelection(), wxS("--output"), target.GetPath()}, output);
        report(window, output, !ok);
    });
    action(wxS("Compile Campaign Preview..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        wxString output;
        if (!run({wxS("campaigns"), root}, output)) { report(window, output, true); return; }
        output.Trim();
        if (output.empty()) { report(window, wxS("Create a campaign first."), true); return; }
        auto campaigns = wxSplit(output, '\n');
        for (auto& campaign : campaigns) campaign.Trim();
        wxSingleChoiceDialog choose(window, wxS("Choose a linear campaign with one named exit sector per map."), wxS("Compile Campaign Preview"), campaigns);
        if (choose.ShowModal() != wxID_OK) return;
        wxFileDialog target(window, wxS("Save development preview outside the mod"), {}, wxS("campaign-preview.zip"), wxS("SSA campaign preview (*.zip)|*.zip"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (target.ShowModal() != wxID_OK) return;
        const bool ok = run({wxS("compile-campaign"), root, wxS("--campaign-id"), choose.GetStringSelection(), wxS("--output"), target.GetPath()}, output);
        report(window, output, !ok);
    });
    action(wxS("Link Campaign Profile..."), [window](wxCommandEvent&) {
        wxFileDialog source(window, wxS("Select an SSA build profile"), {}, {}, wxS("SSA build profile (*.json)|*.json"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (source.ShowModal() != wxID_OK) return;
        wxFileDialog target(window, wxS("Save linked campaign outside source mods"), {}, wxS("linked-campaign.zip"), wxS("SSA linked campaign (*.zip)|*.zip"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (target.ShowModal() != wxID_OK) return;
        wxString output;
        const bool ok = run({wxS("link-campaign"), source.GetPath(), wxS("--output"), target.GetPath()}, output);
        report(window, output, !ok);
    });
    action(wxS("Convert Legacy Texture Mod..."), [window](wxCommandEvent&) {
        wxFileDialog source(window, wxS("Select a saved legacy texture mod"), {}, {}, wxS("SSA mod (*.gro;*.ssm;*.ssaproj)|*.gro;*.ssm;*.ssaproj"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (source.ShowModal() != wxID_OK) return;
        wxFileDialog rom(window, wxS("Select your original SSA ROM"), {}, {}, wxS("GBA ROM (*.gba)|*.gba"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (rom.ShowModal() != wxID_OK) return;
        wxFileDialog target(window, wxS("Save converted mod as a new file"), {}, wxS("graphics.gro"), wxS("SSA mod (*.gro)|*.gro"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (target.ShowModal() != wxID_OK) return;
        wxString output;
        const bool ok = run({wxS("convert-graphics"), source.GetPath(), wxS("--rom"), rom.GetPath(), wxS("--output"), target.GetPath()}, output);
        report(window, output, !ok);
    });
    action(wxS("Save Mod Archive..."), [window](wxCommandEvent&) {
        const auto root = project(window);
        if (root.empty()) return;
        wxFileDialog dlg(window, wxS("Save editable SSA mod for the editor and game"), {}, wxS("campaign.gro"), wxS("SSA mod (*.gro)|*.gro"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (dlg.ShowModal() != wxID_OK) return;
        wxString output;
        const bool ok = run({wxS("pack"), root, wxS("--output"), dlg.GetPath()}, output);
        report(window, output, !ok);
    });
    menu->AppendSeparator();
    action(wxS("Support Status"), [window](wxCommandEvent&) {
        report(window, wxS("SLADE SSA 0.2 development variant\n\n"
            "Available: mod creation, package settings, supported definition templates, indexed-image creation,\n"
            "SLADE graphics painting, strict image saves, resource generation, draft validation\n"
            "and verified mod import/export. Maps use plain UDMF; resources are loose files.\n"
            "Palette changes include staged resources, rollback and interrupted-mod recovery.\n\n"
            "Compile Map Preview builds connected sectors, portals and height changes\n"
            "for the native game's --map-preview. Editable .gro mods load directly in the game.\n"
            "Campaigns support original enemies/items, movers, masked walls and XM music.\n"
            "Compile Campaign Preview adds linear exits and separate map-entry checkpoints.\n"
            "Link Campaign Profile resolves exact dependencies and declared custom-asset overrides.\n"
            "New Mod offers basic and original-replacement starting templates in one .gro format.\n"
            "Import Original Assets adds selected graphics to an open folder or .gro, preserving edits.\n"
            "Choose editing references or replacement targets; campaigns may include original replacements.\n"
            "Keep original image dimensions, indexed palettes, sprite parts and font metrics.\n"
            "Old texture sources load through the graphics compiler; conversion is optional.\n"
            "Save Mod Archive writes an editable .gro for both the editor and game.\n"
            "Dedicated panels edit materials, scenery, audio, campaigns/story, map settings and original graphics.\n"
            "New Definition lists supported types; existing legacy drafts remain editable.\n"
            "Original map import, live reload and custom multiplayer are still pending.\n"
            "Definitions are editable drafts; validation does not certify nested gameplay semantics.\n"
            "Use OpenMPT for XM and Audacity for PCM WAV. Original ROM is never modified."));
    });
    bar->Append(menu, wxS("&SSA"));
}

bool isProjectImage(ArchiveEntry& entry)
{
    return entry.parent() && entry.parent()->entryAtPath("mod.json") && entry.type()->formatId() == "img_png";
}

bool saveProjectMap(ArchiveEntry& entry, MemChunk& edited)
{
    auto failed=[](const wxString& message){global::error=message.utf8_string();if(!self_testing)report(maineditor::window(),message,true);return false;};
    auto* archive=entry.parent();
    if(!archive || !flatMap(&entry))return failed(wxS("Unable to save map references; archive data was retained."));
    if(unsavedEntries(maineditor::window(),archive))
    return failed(wxS("Save open definition edits before saving this map."));
    wxWindowDisabler prevent_editing;
    struct TemporaryFiles {
        wxString input=wxFileName::CreateTempFileName(wxS("ssa-map-input-"));
        wxString output=wxFileName::CreateTempFileName(wxS("ssa-map-output-"));
        ~TemporaryFiles(){if(!input.empty())wxRemoveFile(input);if(!output.empty())wxRemoveFile(output);}
    } files;
    if(files.input.empty() || files.output.empty())return failed(wxS("Unable to create the temporary map reference snapshot."));
    struct Original { shared_ptr<ArchiveEntry> entry; unique_ptr<MemChunk> bytes; string path; };
    vector<Original> originals;
    size_t captured=0;
    for(const auto& item:archive->rootDir()->allEntries())
    {
        captured+=item->size();
        if(originals.size()>=4096 || item->size()>32u*1024u*1024u || captured>256u*1024u*1024u)
            return failed(wxS("Mod exceeds the map-save snapshot limits (4096 files, 32 MiB per file, 256 MiB total)."));
        auto saved=std::make_unique<MemChunk>(item->rawData(),item->size());
        if(saved->size()!=item->size())return failed(wxS("Unable to copy a mod entry for map reference validation."));
        originals.push_back({item,std::move(saved),item->path(true)});
    }
    auto name=entry.path(true);if(!name.empty() && name[0]=='/')name.erase(0,1);
    // Bounded private IPC, not a mod archive: count + UTF-8 path/data records.
    // Capture all logical files: registered definitions need not end in .json.
    wxFile request(files.input,wxFile::write);uint64_t total=0;
    auto word=[&](uint32_t value){uint8_t b[4]={uint8_t(value),uint8_t(value>>8),uint8_t(value>>16),uint8_t(value>>24)};return request.Write(b,4)==4;};
    auto record=[&](const string& path,const uint8_t* data,size_t size){
        total+=size;return path.size()<=1024 && size<=32u*1024u*1024u && total<=264u*1024u*1024u+1024u && word(uint32_t(path.size())) && word(uint32_t(size)) &&
            request.Write(path.data(),path.size())==path.size() && (!size || request.Write(data,size)==size);
    };
    if(!request.IsOpened() || originals.size()+2>4098 || request.Write("SSAREF01",8)!=8 || !word(uint32_t(originals.size()+2)))return failed(wxS("Unable to write the temporary map reference snapshot."));
    for(auto& old:originals){auto path=old.path;if(!path.empty() && path[0]=='/')path.erase(0,1);
        if(!record("before/"+path,old.bytes->data(),old.bytes->size()))return failed(wxS("Unable to write the temporary map reference snapshot."));}
    if(!record("after.udmf",edited.data(),edited.size()) || !record("path.txt",reinterpret_cast<const uint8_t*>(name.data()),name.size()) || !request.Flush() || !request.Close())return failed(wxS("Unable to write the temporary map reference snapshot."));
    wxString message;
    if(!run({wxS("retarget-map-snapshot"),files.input,wxS("--output"),files.output},message))
    return failed(message);
    ZipArchive output;if(!output.open(files.output.utf8_string()))return failed(wxS("Unable to read the validated map reference updates."));
    // wxExecute may pump UI events. Recheck the entire captured input before
    // publishing any definition, including unsaved text buffers.
    if(unsavedEntries(maineditor::window(),archive))return failed(wxS("Mod entries changed during validation. Save definition edits and retry."));
    for(auto& old:originals)
        if(old.entry->path(true)!=old.path || archive->entryAtPath(old.path)!=old.entry.get() || old.bytes->size()!=old.entry->size() ||
           (old.bytes->size() && memcmp(old.bytes->data(),old.entry->rawData(),old.bytes->size())))return failed(wxS("Mod entries changed during validation. Save definition edits and retry."));
    vector<std::pair<ArchiveEntry*,ArchiveEntry*>> updates;
    for(const auto& patch:output.rootDir()->allEntries())
    {
        auto* target=archive->entryAtPath(patch->path(true));
        if(!target || target==&entry || target->isLocked() || target->name()=="mod.json")return failed(wxS("A map reference update targets an unavailable or locked definition."));
        if(std::none_of(originals.begin(),originals.end(),[&](const auto& old){return old.entry.get()==target;}))return failed(wxS("A map reference update targets an unavailable or locked definition."));
        updates.emplace_back(target,patch.get());
    }
    if(entry.isLocked())return failed(wxS("The map is locked; close the other editor and retry."));
    // All allocations and validation have completed. Publish owned buffers by
    // nonthrowing swaps rather than partially importing several entries.
    auto publish=[](ArchiveEntry& target,MemChunk& bytes){
        target.data().swap(bytes);target.updateSize();target.setLoaded();
        target.setType(EntryType::unknownType());target.setState(ArchiveEntry::State::Modified);
    };
    for(auto& update:updates)publish(*update.first,update.second->data());
    publish(entry,edited);return true;
}

bool saveProjectImage(ArchiveEntry& entry, SImage& image)
{
    auto fail = [](const wxString& error) {
        if (!self_testing) wxMessageBox(error, wxS("SSA indexed image"), wxICON_ERROR);
        return false;
    };
    if (image.type() != SImage::Type::PalMask || !image.hasPalette())
        return fail(wxS("SSA artwork must remain indexed. Convert explicitly before saving."));
    if (image.width() < 1 || image.height() < 1 || image.width() > 4096 || image.height() > 4096)
        return fail(wxS("SSA editor image dimensions must be 1..4096."));
    if (image.offset().x || image.offset().y)
        return fail(wxS("Store sprite pivots in the SSA sprite definition. PNG offsets must be zero."));
    std::vector<uint8_t> palette;
    for (int i = 0; i < 256; ++i)
    {
        const auto c = image.palette()->colour(i);
        for (auto value : {c.r, c.g, c.b})
        {
            if (((value >> 3) << 3 | (value >> 3) >> 2) != value)
                return fail(wxS("Palette colors must be exact RGB555 values. Use the mod's shared palette."));
            palette.push_back(value);
        }
    }
    bool masked = false;
    std::vector<uint8_t> original_palette;
    if (!maskPolicy(entry.data(), masked, &original_palette))
        return fail(wxS("The original PNG is outside the SSA indexed profile. Import/convert it explicitly first."));
    if (palette != original_palette)
        return fail(wxS("Change the shared palette with SSA > Apply Edited Shared Palette. Image saves preserve its entries."));
    std::vector<uint8_t> rows;
    for (int y = 0; y < image.height(); ++y)
    {
        rows.push_back(0);
        for (int x = 0; x < image.width(); ++x)
        {
            const auto alpha = image.pixelAt(x, y).a;
            auto index = image.pixelIndexAt(x, y);
            if (alpha != 0 && alpha != 255)
                return fail(wxS("SSA images cannot contain partial alpha."));
            if (!masked && alpha != 255)
                return fail(wxS("This image is opaque. Create a masked image to use the eraser."));
            if (masked && alpha == 0) index = 0;
            if (masked && alpha == 255 && index == 0)
                return fail(wxS("Index 0 is reserved for transparency in this masked image."));
            rows.push_back(index);
        }
    }
    uLongf size = compressBound(static_cast<uLong>(rows.size()));
    std::vector<uint8_t> compressed(size);
    if (compress2(compressed.data(), &size, rows.data(), static_cast<uLong>(rows.size()), 9) != Z_OK)
        return fail(wxS("PNG compression failed; previous entry retained."));
    compressed.resize(size);
    std::vector<uint8_t> result{137, 80, 78, 71, 13, 10, 26, 10}, header;
    u32(header, image.width()); u32(header, image.height());
    header.insert(header.end(), {8, 3, 0, 0, 0});
    chunk(result, "IHDR", header); chunk(result, "PLTE", palette);
    if (masked) chunk(result, "tRNS", {0});
    chunk(result, "IDAT", compressed); chunk(result, "IEND", {});
    return entry.importMem(result.data(), static_cast<uint32_t>(result.size()));
}

bool referenceEditorTest(Archive* archive,MapEditorWindow* editor)
{
    struct Testing { bool old=self_testing;Testing(){self_testing=true;}~Testing(){self_testing=old;} } testing;
    auto failure=[](int line){global::error=fmt::format("Reference test line {}: {}",line,global::error);return false;};
    auto& ctx=mapeditor::editContext();auto& map=ctx.map();
    auto* definition=archive->entryAtPath("definitions/map/first.map.json");
    auto* head=archive->entryAtPath("maps/first.udmf");if(!definition || !head)return failure(__LINE__);
    const auto original=definition->data().asString();auto text=original;
    auto at=text.find("\"gameplay\": {}");if(at==string::npos)return failure(__LINE__);
    text.replace(at,14,"\"gameplay\": {\"encounters\": {\"gate\": {\"activateSector\": 0}}}");
    if(!definition->importMem(text.data(),uint32_t(text.size())) || !editor->saveMap())return failure(__LINE__);
    auto* sector=map.sector(0);auto id=sector->stringProperty("user_ssa_id");
    if(definition->data().asString().find("\"activateSector\": \""+id+"\"")==string::npos)return failure(__LINE__);
    wxMilliSleep(2);ctx.beginUndoRecord("SSA copy test",true,true,false);
    auto* cloned=map.createSector();cloned->copy(sector);auto clone_id=cloned->stringProperty("user_ssa_id");
    ctx.endUndoRecord();if(clone_id.empty() || clone_id==id || !cloned->stringProperty("user_ssa_aliases").empty())return failure(__LINE__);
    // Property paste retains the recipient identity; a new copy has its own.
    sector->copy(cloned);if(sector->stringProperty("user_ssa_id")!=id)return failure(__LINE__);
    text=definition->data().asString();auto key="\"activateSector\": \""+id+"\"";at=text.find(key);
    text.replace(at,key.size(),"\"activateSector\": \""+clone_id+"\"");
    if(!definition->importMem(text.data(),uint32_t(text.size())) || !editor->saveMap())return failure(__LINE__);
    wxMilliSleep(2);ctx.setEditMode(mapeditor::Mode::Sectors);ctx.selection().clear();
    ctx.selection().select(mapeditor::Item(0,mapeditor::ItemType::Sector));ctx.selection().select(mapeditor::Item(1,mapeditor::ItemType::Sector));
    ctx.edit2D().joinSectors(false);
    if(map.mapData().sectors().size()!=1 || sector->stringProperty("user_ssa_aliases").find(clone_id)==string::npos || !editor->saveMap())return failure(__LINE__);
    const auto migrated=definition->data().asString();
    ctx.doUndo();if(map.mapData().sectors().size()!=2 || !sector->stringProperty("user_ssa_aliases").empty() || !editor->saveMap())return failure(__LINE__);
    ctx.doRedo();if(map.mapData().sectors().size()!=1 || !editor->saveMap() || definition->data().asString()!=migrated)return failure(__LINE__);
    // Missing-reference rejection must publish neither the map nor its JSON.
    const auto saved_map=head->data().asString();const auto aliases=sector->stringProperty("user_ssa_aliases");
    sector->setStringProperty("user_ssa_aliases","");
    if(editor->saveMap() || head->data().asString()!=saved_map || definition->data().asString()!=migrated)return failure(__LINE__);
    sector->setStringProperty("user_ssa_aliases",aliases);
    if(!definition->importMem(original.data(),uint32_t(original.size())) || !editor->saveMap())return failure(__LINE__);
    wxMilliSleep(2);ctx.beginUndoRecord("SSA split test",true,true,false);
    auto* line=map.line(0);const auto line_id=line->stringProperty("user_ssa_id");
    const Vec2d middle{(line->v1()->xPos()+line->v2()->xPos())/2,(line->v1()->yPos()+line->v2()->yPos())/2};
    auto* vertex=map.createVertex(middle);auto* split=map.splitLine(line,vertex);const auto split_id=split->stringProperty("user_ssa_id");
    ctx.endUndoRecord();
    if(line_id==split_id || split_id.empty() || line->stringProperty("user_ssa_id")!=line_id || !editor->saveMap())return failure(__LINE__);
    ctx.doUndo();if(map.mapData().lines().size()!=4 || !editor->saveMap())return failure(__LINE__);
    ctx.doRedo();if(map.mapData().lines().size()!=5 || split->stringProperty("user_ssa_id")!=split_id || !editor->saveMap())return failure(__LINE__);
    ctx.doUndo();sector->setStringProperty("user_ssa_aliases","");
    if(map.mapData().lines().size()!=4 || !editor->saveMap())return failure(__LINE__);
    // Use the real clipboard path, including its intermediate object copies.
    wxMilliSleep(2);ctx.setEditMode(mapeditor::Mode::Sectors);ctx.selection().clear();
    ctx.selection().select(mapeditor::Item(0,mapeditor::ItemType::Sector));
    ctx.edit2D().copy();ctx.edit2D().paste({768,128});
    if(map.nSectors()!=2 || map.sector(0)->stringProperty("user_ssa_id")!=id || !editor->saveMap())return failure(__LINE__);
    const auto pasted_id=map.sector(1)->stringProperty("user_ssa_id");
    if(pasted_id.empty() || pasted_id==id)return failure(__LINE__);
    ctx.doUndo();if(map.nSectors()!=1 || !editor->saveMap())return failure(__LINE__);
    ctx.doRedo();if(map.nSectors()!=2 || map.sector(1)->stringProperty("user_ssa_id")!=pasted_id || !editor->saveMap())return failure(__LINE__);
    ctx.doUndo();if(!editor->saveMap())return failure(__LINE__);
    // Drawing a divider creates a new sector; the original keeps its binding.
    wxMilliSleep(2);ctx.selection().clear();ctx.lineDraw().begin();
    ctx.lineDraw().addPoint({128,0});ctx.lineDraw().addPoint({128,256});ctx.lineDraw().end();
    ctx.input().setMouseState(mapeditor::Input::MouseState::Normal);
    if(map.nSectors()!=2 || map.sector(0)->stringProperty("user_ssa_id")!=id){global::error=fmt::format("Divider sectors {}, original {}, expected {}",map.nSectors(),map.sector(0)->stringProperty("user_ssa_id"),id);return failure(__LINE__);}
    if(!editor->saveMap())return failure(__LINE__);
    const auto split_sector_id=map.sector(1)->stringProperty("user_ssa_id");
    if(split_sector_id.empty() || split_sector_id==id)return failure(__LINE__);
    ctx.doUndo();if(map.nSectors()!=1 || !editor->saveMap())return failure(__LINE__);
    ctx.doRedo();if(map.nSectors()!=2 || map.sector(1)->stringProperty("user_ssa_id")!=split_sector_id || !editor->saveMap())return failure(__LINE__);
    ctx.doUndo();
    return map.mapData().lines().size()==4 && editor->saveMap() && archive->save();
}

bool integrationTest(const wxString& directory)
{
    wxFileName::Mkdir(directory, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    const auto root = directory + wxString::Format(wxS("/project-%lu"), wxGetProcessId());
    wxString output, details;
    bool ok = maineditor::window()->GetMenuBar()->FindMenu(wxS("SSA")) != wxNOT_FOUND;
    ok = spriteEditorIntegration(directory) && ok;
    ok = materialEditorIntegration(directory) && ok;
    ok = audioEditorIntegration(directory) && ok;
    ok = familyEditorIntegration(directory) && ok;
    ok = storyEditorIntegration(directory) && ok;
    ok = entryEditorIntegration(directory) && ok;
    ok = actorEditorIntegration(directory) && ok;
    ok = atlasEditorIntegration(directory) && ok;
    ok = controlEditorIntegration(directory) && ok;
    ok = encounterEditorIntegration(directory) && ok;
    ok = graphicsEditorIntegration(directory) && ok;
    ok = exitEditorIntegration(directory) && ok;
    ok = packageEditorIntegration(directory) && ok;
    ok = arenaEditorIntegration(directory) && ok;
    ok = profileEditorIntegration(directory) && ok;
    ok = declarationEditorIntegration(directory) && ok;
    ok = usefulAction("arch_mapeditor") && usefulAction("pgfx_mirror") && !usefulAction("arch_texeditor") && !usefulAction("arch_scripts_compileacs") && ok;
    auto legacy = std::make_shared<ArchiveEntry>("legacy.wad");
    const uint8_t empty_wad[]{'P','W','A','D',0,0,0,0,12,0,0,0};
    legacy->importMem(empty_wad, sizeof(empty_wad));
    ok = !app::archiveManager().openArchive(legacy.get(), false, true) && ok;
    const auto legacy_path = (directory + wxS("/legacy-resource.wad")).utf8_string();
    ok = legacy->data().exportFile(legacy_path) && ok;
    // Exercise the persisted-resource path as well as normal File/Open.
    ArchiveManager resource_manager;
    ok = resource_manager.addBaseResourcePath(legacy_path) && ok;
    ok = !resource_manager.openBaseResource(0) && !resource_manager.baseResourceArchive() && ok;
    {
        GfxEntryPanel panel(maineditor::window());
        for (const auto* name : {"ssa-disabled-xoffset", "ssa-disabled-yoffset", "ssa-disabled-offset-type", "ssa-disabled-auto-offset"})
        {
            auto* control = wxWindow::FindWindowByName(name, &panel);
            ok = control && !control->IsShown() && !control->IsEnabled() && ok;
        }
        ok = !panel.handleEntryPanelAction("pgfx_offsetpaste") && ok;
    }
    details += wxString(wxS("Legacy resource rejection and SSA graphics controls: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
    ok = run({wxS("init"), root, wxS("--name"), wxS("nativecheck")}, output) && ok;
    details += output;
    if (ok) ok = run({wxS("map"), root, wxS("--name"), wxS("first")}, output);
    details += output;
    if (ok)
    {
        reopen(root);
        ok = maineditor::currentArchive() && maineditor::currentArchive()->formatId() == "folder";
        ok = game::configuration().openConfig("ssa", "", MapFormat::UDMF) && ok;
        auto* source_archive=maineditor::currentArchive();
        const auto maps=source_archive->detectMaps();
        ok=loose_resources && loose_resources->entryAtPath("PLAYPAL") && loose_resources->entryAtPath("textures/SSAWALL.png") && ok;
        SLADEMap map;
        ok = maps.size() == 1 && map.readMap(maps[0]) && ok;
        if (ok)
        {
            ok = map.mapData().vertices().size() == 4 && map.mapData().lines().size() == 4 &&
                 map.mapData().sectors().size() == 1 && map.mapData().things().size() == 1;
            if (ok)
            {
                // Exercise missing-ID assignment without changing IDs on other objects.
                map.mapData().vertices()[0]->props().remove("user_ssa_id");
                map.mapData().sectors()[0]->setStringProperty("user_ssa_exit", "leave");
                vector<ArchiveEntry*> entries;
                ok = map.writeMap(entries) && ok;
                auto head=maps[0].head.lock();
                for(auto* entry:entries){if(entry->name()=="TEXTMAP")ok=head->importMemChunk(entry->data()) && ok;delete entry;}
                head->setType(EntryType::mapMarkerType());ok=source_archive->save() && ok;
                ok = run({wxS("validate"), root}, output) && ok;
                details += output;
            }
        }
        if (ok)
        {
            auto archive = app::archiveManager().getArchive(root.utf8_string());
            auto descriptions = archive ? archive->detectMaps() : vector<Archive::MapDesc>{};
            auto* editor = mapeditor::window();
            ok = descriptions.size() == 1 && editor->openMap(descriptions[0]);
            if (ok)
            {
                auto* sector = mapeditor::editContext().map().mapData().sectors()[0];
                ok = sector->stringProperty("user_ssa_exit") == "leave" && ok;
                sector->setStringProperty("user_ssa_exit", "");
                mapeditor::editContext().map().mapData().vertices()[0]->props().remove("user_ssa_id");
                ok = editor->saveMap() && archive->save() && ok;
                if (ok) ok = run({wxS("validate"), root}, output);
                if(!ok)details += wxString::FromUTF8(global::error)+wxS("\n");
                details += wxString(wxS("Interactive map save path: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
                details += output;
                if(ok){ok=referenceEditorTest(archive.get(),editor);details+=wxString(wxS("Map reference migration, copy, split, merge, undo/redo and failed-save atomicity: "))+(ok?wxS("PASS\n"):wxS("FAIL\n"));}
            }
            if(!ok)details+=wxString::FromUTF8(global::error)+wxS("\n");
            editor->closeMap();
            editor->Hide();
        }
    }
    if (ok)
    {
        const auto preview = directory + wxS("/native-map-preview.zip");
        ok = run({wxS("compile-map"), root, wxS("--map-id"), wxS("nativecheck:map/first"), wxS("--output"), preview}, output) && wxFileExists(preview);
        details += output;
    }
    wxString link_profile;
    if (ok && wxGetEnv(wxS("SSA_LINK_TEST_PROFILE"), &link_profile))
    {
        const auto preview = directory + wxS("/native-linked-preview.zip");
        ok = run({wxS("link-campaign"), link_profile, wxS("--output"), preview}, output) && wxFileExists(preview);
        details += wxString(wxS("Native campaign link bridge: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
        details += output;
        if (ok) ok = run({wxS("export-mod"), link_profile, wxS("--output"), directory + wxS("/native-campaign.ssamod")}, output);
        details += wxString(wxS("Runtime campaign export bridge: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
        details += output;
    }
    wxString texture_project, texture_rom;
    if (ok && wxGetEnv(wxS("SSA_TEXTURE_TEST_PROJECT"), &texture_project) && wxGetEnv(wxS("SSA_TEXTURE_TEST_ROM"), &texture_rom))
    {
        const auto preview = directory + wxS("/native-texture-preview.zip");
        ok = run({wxS("compile-texture-overrides"), texture_project, wxS("--rom"), texture_rom, wxS("--output"), preview}, output) && wxFileExists(preview);
        details += wxString(wxS("Native original texture bridge: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
        details += output;
        if (ok) ok = run({wxS("export-mod"), texture_project, wxS("--rom"), texture_rom, wxS("--output"), directory + wxS("/native-textures.ssamod")}, output);
        details += wxString(wxS("Runtime texture export bridge: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
        details += output;
    }
    if (ok)
    {
        const auto mod_path = directory + wxS("/native-editable.gro");
        ok = run({wxS("pack"), root, wxS("--output"), mod_path}, output);
        if (ok) ok = openProjectPath(mod_path);
        auto archive = ok ? app::archiveManager().openArchive(mod_path.utf8_string()) : nullptr;
        auto* manifest = archive ? archive->entryAtPath("mod.json") : nullptr;
        ok = manifest && archive->formatId() == "zip" && !archive->entryAtPath("authoring-index.json");
        if (ok)
        {
            auto* map_entry = archive->entryAtPath("maps/first.udmf");
            auto descriptions=map_entry?archive->detectMaps():vector<Archive::MapDesc>{};
            ok=ok && !archive->entryAtPath("resources.zip") && archive->entryAtPath("resources/PLAYPAL");
            ok = ok && descriptions.size() == 1;
            if (ok)
            {
                auto* editor = mapeditor::window();
                ok = editor->openMap(descriptions[0]) && referenceEditorTest(archive.get(),editor);
                details += wxString(wxS("GRO map reference editing: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
                editor->closeMap();editor->Hide();
            }
            auto text = wxString::FromUTF8(reinterpret_cast<const char*>(manifest->rawData()), manifest->size()) + wxS("\n");
            const auto bytes = text.utf8_string();
            ok = manifest->importMem(bytes.data(), static_cast<uint32_t>(bytes.size())) && archive->save() && ok;
            const auto restored = directory + wxString::Format(wxS("/gro-reopened-%lu"), wxGetProcessId());
            // Match the normal backend mutation path: close saved archive views
            // before reopening their content in a new directory.
            if(loose_resources){app::archiveManager().closeArchive(loose_resources.get());loose_resources.reset();}
            if(ok)ok=manager()->closeArchive(archive.get());
            archive.reset();
            if (ok) ok = run({wxS("unpack"), restored, wxS("--source"), mod_path}, output);
            if(ok)ok=openProjectPath(mod_path);
            details += output;
        }
        details += wxString(wxS("Editable GRO open/save/reopen: ")) + (ok ? wxS("PASS\n") : wxS("FAIL\n"));
    }
    if (ok && !texture_rom.empty())
    {
        const auto mod_path=project(maineditor::window(),true);
        auto* archive=maineditor::currentArchive();
        ok=!mod_path.empty() && archive && manager()->closeArchive(archive);
        if(ok)ok=run({wxS("import-original-assets"),mod_path,wxS("--rom"),texture_rom,
            wxS("--graphics-select"),wxS("skies"),wxS("--import-mode"),wxS("references")},output);
        details+=output;
        if(ok)ok=openProjectPath(mod_path);
        archive=maineditor::currentArchive();
        ok=ok && archive && archive->entryAtPath("original/sky/egypt.png") && archive->entryAtPath("original/sky/rome.png") && archive->entryAtPath("maps/first.udmf");
        auto* menus=maineditor::window()->GetMenuBar();
        ok=ok && menus && menus->FindMenuItem(wxS("SSA"),wxS("New Mod..."))!=wxNOT_FOUND &&
            menus->FindMenuItem(wxS("SSA"),wxS("Import Original Assets..."))!=wxNOT_FOUND &&
            menus->FindMenuItem(wxS("SSA"),wxS("New Original Graphics Mod..."))==wxNOT_FOUND;
        details+=wxString(wxS("Unified New Mod menu and existing GRO asset import: "))+(ok?wxS("PASS\n"):wxS("FAIL\n"));
    }
    wxString original_rom, original_work;
    if (ok && wxGetEnv(wxS("SSA_ORIGINAL_MAP_TEST_ROM"), &original_rom) && wxGetEnv(wxS("SSA_ORIGINAL_MAP_TEST_WORK"), &original_work))
    {
        wxString adapted_value;const bool adapted=wxGetEnv(wxS("SSA_ORIGINAL_MAP_TEST_ADAPTED"),&adapted_value) && adapted_value==wxS("1");
        auto* menus=maineditor::window()->GetMenuBar();
        ok=menus && menus->FindMenuItem(wxS("SSA"),wxS("Import Original Map..."))!=wxNOT_FOUND;
        for (int index : {0,6})
        {
            if (!ok) break;
            const auto target=original_work+wxString::Format(wxS("/native-import-%d"),index);
            ok=run({wxS("import-original-map"),target,wxS("--name"),wxS("imported"),wxS("--rom"),original_rom,
                wxS("--original-map"),wxString::Format(wxS("%d"),index),wxS("--map-conversion"),adapted?wxS("adapted"):wxS("draft")},output);
            details+=output;
            for (int packed=0;packed<2 && ok;++packed)
            {
                const auto path=packed?target+wxS(".gro"):target;
                if (packed) ok=run({wxS("pack"),target,wxS("--output"),path},output);
                if (ok) ok=openProjectPath(path);
                auto* archive=ok?maineditor::currentArchive():nullptr;
                auto maps=archive?archive->detectMaps():vector<Archive::MapDesc>{};
                auto* editor=mapeditor::window();
                ok=ok && archive->entryAtPath("import/original-map.json") && maps.size()==1 && editor->openMap(maps[0]);
                if (ok)
                {
                    auto& data=mapeditor::editContext().map().mapData();
                    ok=data.sectors().size()==(adapted?(index==0?186u:201u):(index==0?63u:46u)) && data.lines().size()==(adapted?(index==0?646u:642u):(index==0?514u:488u)) && data.things().size()==(adapted?(index==0?15u:20u):1u) && editor->saveMap() && archive->save();
                    editor->closeMap();editor->Hide();
                }
                if (archive) ok=manager()->closeArchive(archive) && ok;
                details+=wxString::Format(wxS("Original map %d %s map-editor open/save: "),index,packed?wxS("GRO"):wxS("folder"))+(ok?wxS("PASS\n"):wxS("FAIL\n"));
            }
        }
    }
    wxFile result(directory + wxS("/integration-result.txt"), wxFile::write);
    result.Write((ok ? wxS("PASS\n") : wxS("FAIL\n")) + details);
    return ok;
}

bool selfTest(const wxString& directory)
{
    self_testing = true;
    EntryDataFormat::initBuiltinFormats();
    EntryType::initTypes();
    SIFormat::initFormats();
    wxFileName::Mkdir(directory, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    Palette palette;
    for (int i = 0; i < 256; ++i)
    {
        const uint8_t c = ((i % 32) << 3) | ((i % 32) >> 2);
        palette.setColour(i, ColRGBA(c, c, c));
    }
    bool ok = true;
    ok = zipSafetyTest(directory) && ok;
    wxFile config_file(directory + wxS("/../ssa/ssa.cfg"));
    wxString config_text;
    ok = config_file.IsOpened() && config_file.ReadAll(&config_text) && ok;
    if (ok)
    {
        auto& config = game::configuration();
        ok = config.readConfiguration(config_text.utf8_string(), "ssa.cfg", MapFormat::UDMF) && ok;
        const auto& types = config.allThingTypes();
        ok = config.udmfNamespace() == "ssa" && types.size() == 8 && ok;
        for (int type : {1, 2, 3, 100, 101, 102, 103, 104})
            ok = types.find(type) != types.end() && ok;
    }
    for (bool masked : {false, true})
    {
        SImage image;
        image.create(256, 2, SImage::Type::PalMask, &palette);
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 256; ++x)
                image.setPixel(x, y, static_cast<uint8_t>(x), masked && x == 0 ? 0 : 255);
        ArchiveEntry entry("fixture.png");
        // Establish the asset's declared mask mode before the first strict save.
        std::vector<uint8_t> seed{137,80,78,71,13,10,26,10}, header;
        u32(header, 256); u32(header, 2); header.insert(header.end(), {8,3,0,0,0});
        chunk(seed,"IHDR",header);
        std::vector<uint8_t> plte, raw;
        for (int i = 0; i < 256; ++i)
        {
            auto c = palette.colour(i);
            plte.insert(plte.end(), {c.r,c.g,c.b});
        }
        chunk(seed,"PLTE",plte);
        if (masked) chunk(seed,"tRNS",{0});
        for (int y = 0; y < 2; ++y) { raw.push_back(0); for (int x = 0; x < 256; ++x) raw.push_back(x); }
        uLongf compressed_size = compressBound(static_cast<uLong>(raw.size()));
        std::vector<uint8_t> compressed(compressed_size);
        if (compress2(compressed.data(), &compressed_size, raw.data(), static_cast<uLong>(raw.size()), 9) != Z_OK) return false;
        compressed.resize(compressed_size);
        chunk(seed,"IDAT",compressed);
        chunk(seed,"IEND",{});
        entry.importMem(seed.data(), static_cast<uint32_t>(seed.size()));
        ok = saveProjectImage(entry, image) && ok;
        SImage loaded;
        ok = loaded.open(entry.data()) && ok;
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 256; ++x)
                ok = loaded.pixelIndexAt(x,y) == x && loaded.pixelAt(x,y).a == (masked && x==0 ? 0 : 255) && ok;
        const auto name = directory + (masked ? wxS("/masked.png") : wxS("/opaque.png"));
        ok = entry.data().exportFile(name.utf8_string()) && ok;
        const auto original = entry.size();
        image.setPixel(1, 0, static_cast<uint8_t>(1), 128);
        ok = !saveProjectImage(entry, image) && entry.size() == original && ok;
        image.setPixel(1, 0, static_cast<uint8_t>(1), 255);
        image.palette()->setColour(1, ColRGBA(16,16,16));
        ok = !saveProjectImage(entry, image) && entry.size() == original && ok;
    }
    self_testing = false;
    wxFile file(directory + wxS("/result.txt"), wxFile::write);
    file.Write(ok ? wxS("PASS: SSA configuration, native indexed save/load, all indices, duplicate colors, opaque/masked zero, partial-alpha and palette-change rejection\n")
                  : wxS("FAIL\n"));
    return ok;
}
}
