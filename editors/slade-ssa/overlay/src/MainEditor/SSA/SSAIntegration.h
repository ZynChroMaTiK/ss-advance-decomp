#pragma once

class wxWindow;
class wxMenuBar;
class wxString;
namespace slade
{
class ArchiveEntry;
class SImage;
class MemChunk;
namespace ssa
{
void installMenu(wxWindow* window, wxMenuBar* bar);
bool openProjectPath(const wxString& path);
bool isProjectImage(ArchiveEntry& entry);
bool saveProjectImage(ArchiveEntry& entry, SImage& image);
bool saveProjectMap(ArchiveEntry& entry, MemChunk& edited);
bool selfTest(const wxString& directory);
bool integrationTest(const wxString& directory);
}
}
