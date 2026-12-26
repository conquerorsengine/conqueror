#include "HubLearn.h"
#include "Scripting/NativeDocs.h"

#include <imgui.h>
#include <IconsFontAwesome6.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <unordered_map>

#include "Core/Utils/FileSystem.h"

namespace Conqueror::Launcher
{
    namespace
    {
        struct BuiltInGuide
        {
            const char* Title;
            const char* Icon;
            const char* Summary;
            const char* Body;
        };

        // The short guides shown when Docs/Learn is missing (a custom build without the folder)
        const std::vector<BuiltInGuide>& BuiltInGuides()
        {
        static const std::vector<BuiltInGuide> s_Guides = {
            { "Getting Started", ICON_FA_FLAG_CHECKERED, "Editor layout, creating objects, Play mode and saving.",
              R"(# The editor at a glance
The Hierarchy (left) lists the objects of the open scene. The Scene view (center) is where you build the level; the Game view shows what the player sees. The Inspector (right) edits the selected object's components. The Content Browser (bottom) holds your project's files.

# Create and arrange objects
- Right-click the Hierarchy or use GameObject to add cubes, sprites, lights, tilemaps and more.
- Drag a prefab, model, sprite or sound from the Content Browser into the Scene view or Hierarchy.
- Move (W), rotate (E) and scale (R) with the gizmo. F frames the selection. Ctrl+D duplicates.
- Every Inspector change can be undone with Ctrl+Z.

# Play your game
Press Play (Ctrl+P). The Game view receives keyboard and mouse input while it is focused - click it first. Changes made while playing are thrown away when you stop, just like in Unity.

# Save
Ctrl+S saves the scene. The project file (.cqproj) stores the start scene and project-wide settings such as physics and layers.)" },
            { "Scripting", ICON_FA_CODE, "Write gameplay code in ConquerorScript, LuaQ, C#, Python, Java, C++, C, Rust or Zig.",
              R"(# Your first script
Create a script from the Content Browser (Create > Script) and drag it onto an object. Public fields appear in the Inspector.
```
using nativebridge;

script Spinner : ConquerorScript
{
    public float speed = 90.0;

    func Update(dt)
    {
        var r = GetRotation();
        SetRotation(r.x, r.y + speed * dt, r.z);
    }
}
```
# Lifecycle
- Awake / Start: once, when the object starts playing.
- Update(dt) every frame, LateUpdate(dt) after all updates, FixedUpdate(dt) every physics step.
- OnCollisionEnter / Stay / Exit and OnTriggerEnter / Exit (2D: ...2D) receive (other, name).

# Input
IsKeyPressed("Space") is true while held, IsKeyDown("Space") only on the frame it was pressed. GetMousePosition(), IsMouseButtonDown(0) and ScreenPointToRay(x, y) let you pick objects.

# Other languages
The same engine API ("nativebridge") is available in LuaQ (.luaq), C# (.cs), Python (.py), Java (.java), C++ (.cpp), C (.c), Rust (.rs) and Zig (.zig). Visual Scripts (.cqgraph) compile to ConquerorScript.)" },
            { "Physics", ICON_FA_WEIGHT_HANGING, "Rigidbodies, colliders, joints, queries and the MuJoCo backend.",
              R"(# Bodies and colliders
Add a Rigidbody and a collider (Box, Sphere, Capsule, Mesh) to make an object fall and collide. A collider without a Rigidbody is static scenery. Colliders on children combine into their parent's body.

# 2D
2D games use Rigidbody 2D with Box / Circle / Capsule / Polygon / Edge colliders, joints and effectors (one-way platforms, buoyancy, area forces). Tilemap Collider 2D turns solid tiles into collision.

# Queries
```
var hit = Raycast(p.x, p.y, p.z, 0, -1, 0, 10);
if (hit != null) { print(hit.name, hit.distance); }
```
# Physics engines
Project Settings > Physics selects Jolt (default, fastest) or MuJoCo (research-grade articulated dynamics). Both use the same components.)" },
            { "Prefabs & Addons", ICON_FA_CUBES_STACKED, "Reusable objects and editor extensions.",
              R"(# Prefabs
Drag an object from the Hierarchy into the Content Browser to save it as a .cqprefab. Drag the prefab back into the scene to create instances. Edit an instance and press Apply in its Prefab Instance component to update the asset, or Revert to discard changes. Scripts can spawn prefabs:
```
var enemy = Instantiate("Assets/Prefabs/Enemy.cqprefab", 0, 1, 5);
```
# Addons
Addons extend the editor with menus, ADDONS-tab tools, panels, script components and prefabs. Open Addons > Addon Manager to install built-in addons (Quick Tools, Scene Stats, Hex Board Kit, Day / Night Cycle) or press Create to start your own. An addon is a folder with addon.yaml and an editor script:
```
script MyTool : ConquerorScript
{
    func OnLoad() { EditorAddToolButton("Hello", "star", "SayHello"); }
    func SayHello() { EditorNotify("Hello from my addon!"); }
}
```)" },
            { "2D, Tilemaps & Grids", ICON_FA_TABLE_CELLS, "Sprites, tile painting, hex grids and pathfinding.",
              R"(# Tilemaps
GameObject > 2D Object > Tilemap creates a Grid with a Tilemap. Open Window > Tile Palette to paint (B), box fill (U), flood fill (G), erase (D) and pick (I). Grids can be rectangular, isometric or hexagonal, flat in 2D or on the XZ plane as a 3D board.

# Pathfinding
```
var path = GridFindPath(map, 0, 0, 5, 3);
for (var cell in path) { print(cell.x, cell.y); }
```
GridNeighbors, GridDistance (true hex distance), GridCellToWorld and GridScreenToCell (mouse picking) make board games easy.)" },
            { "Keyboard Shortcuts", ICON_FA_KEYBOARD, "The most useful editor shortcuts.",
              R"(# Editing
- Ctrl+Z / Ctrl+Y: undo / redo
- Ctrl+C / Ctrl+V / Ctrl+X / Ctrl+D: copy, paste, cut, duplicate
- Delete: delete selection
- F: frame selection, Q/W/E/R: select, move, rotate, scale

# Scene and play
- Ctrl+S: save scene, Ctrl+N: new scene, Ctrl+O: open scene
- Ctrl+P: play / stop

# Tile Palette
- B brush, U box fill, G flood fill, D erase, I picker, [ and ] rotate the brush (Shift flips it), - and = brush size, 1-9 select tile)" },
        };
        return s_Guides;
        }

        const char* IconFor(const std::string& name)
        {
            static const std::map<std::string, const char*> s_Icons = {
                { "flag", ICON_FA_FLAG_CHECKERED }, { "editor", ICON_FA_WINDOW_MAXIMIZE }, { "scene", ICON_FA_CUBE }, { "objects", ICON_FA_CUBES },
                { "prefab", ICON_FA_CUBES_STACKED }, { "code", ICON_FA_CODE }, { "graph", ICON_FA_DIAGRAM_PROJECT }, { "render", ICON_FA_PALETTE },
                { "light", ICON_FA_LIGHTBULB }, { "aa", ICON_FA_WAND_MAGIC_SPARKLES }, { "physics", ICON_FA_WEIGHT_HANGING }, { "animation", ICON_FA_PERSON_RUNNING },
                { "audio", ICON_FA_VOLUME_HIGH }, { "ui", ICON_FA_TABLE_COLUMNS }, { "particles", ICON_FA_FIRE }, { "ai", ICON_FA_ROBOT },
                { "grid", ICON_FA_TABLE_CELLS }, { "terrain", ICON_FA_MOUNTAIN }, { "input", ICON_FA_GAMEPAD }, { "network", ICON_FA_NETWORK_WIRED },
                { "xr", ICON_FA_VR_CARDBOARD }, { "build", ICON_FA_BOX_ARCHIVE }, { "performance", ICON_FA_GAUGE_HIGH }, { "addons", ICON_FA_PUZZLE_PIECE },
                { "settings", ICON_FA_GEAR }, { "console", ICON_FA_TERMINAL }, { "keyboard", ICON_FA_KEYBOARD }, { "book", ICON_FA_BOOK },
            };
            const auto it = s_Icons.find(name);
            return it != s_Icons.end() ? it->second : ICON_FA_BOOK;
        }

        std::string Trim(std::string s)
        {
            while (!s.empty() && std::isspace((unsigned char)s.back()))
                s.pop_back();
            size_t i = 0;
            while (i < s.size() && std::isspace((unsigned char)s[i]))
                ++i;
            return s.substr(i);
        }

        // One page: "# Title", "<!-- icon: x | summary: y -->", body
        bool LoadGuide(const std::filesystem::path& file, LearnGuide& out)
        {
            std::ifstream in(file, std::ios::binary);
            if (!in)
                return false;
            std::string line, body;
            bool titled = false, meta = false;
            while (std::getline(in, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (!titled)
                {
                    if (line.rfind("# ", 0) != 0)
                        continue;
                    out.Title = Trim(line.substr(2));
                    titled = true;
                    continue;
                }
                if (!meta && line.rfind("<!--", 0) == 0)
                {
                    meta = true;
                    const size_t end = line.find("-->");
                    const std::string inner = line.substr(4, end == std::string::npos ? std::string::npos : end - 4);
                    std::istringstream parts(inner);
                    std::string part;
                    while (std::getline(parts, part, '|'))
                    {
                        const size_t colon = part.find(':');
                        if (colon == std::string::npos)
                            continue;
                        const std::string key = Trim(part.substr(0, colon)), value = Trim(part.substr(colon + 1));
                        if (key == "icon")
                            out.Icon = IconFor(value);
                        else if (key == "summary")
                            out.Summary = value;
                    }
                    continue;
                }
                body += line;
                body += '\n';
            }
            if (!titled)
                return false;
            if (out.Icon.empty())
                out.Icon = ICON_FA_BOOK;
            out.Body = body;
            return true;
        }

        std::vector<std::filesystem::path> LearnFolders()
        {
            std::vector<std::filesystem::path> dirs;
            const std::string exe = FileSystem::GetExecutablePath();
            if (!exe.empty())
            {
                const std::filesystem::path bin = std::filesystem::path(exe).parent_path();
                dirs.push_back(bin / "Docs" / "Learn");
                dirs.push_back(bin.parent_path() / "Docs" / "Learn");
            }
            std::error_code ec;
            dirs.push_back(std::filesystem::current_path(ec) / "Docs" / "Learn");
            return dirs;
        }
    }

    const std::vector<LearnGuide>& GetGuides()
    {
        static std::vector<LearnGuide> s_Guides;
        static bool s_Loaded = false;
        if (s_Loaded)
            return s_Guides;
        s_Loaded = true;
        for (const auto& dir : LearnFolders())
        {
            std::error_code ec;
            if (!std::filesystem::is_directory(dir, ec))
                continue;
            std::vector<std::filesystem::path> files;
            for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
                if (entry.is_regular_file() && entry.path().extension() == ".md" && entry.path().filename() != "README.md")
                    files.push_back(entry.path());
            std::sort(files.begin(), files.end());   // the pages are numbered (01-..., 02-...)
            for (const auto& f : files)
            {
                LearnGuide g;
                if (LoadGuide(f, g))
                    s_Guides.push_back(std::move(g));
            }
            if (!s_Guides.empty())
                return s_Guides;
        }
        for (const auto& b : BuiltInGuides())
            s_Guides.push_back({ b.Title, b.Icon, b.Summary, b.Body });
        return s_Guides;
    }

    namespace
    {
        // **bold** and `code` markers are dropped (ImGui draws one style per text run); [text](url) shows the text
        std::string Inline(const std::string& s)
        {
            std::string out;
            out.reserve(s.size());
            for (size_t i = 0; i < s.size(); ++i)
            {
                if (s.compare(i, 2, "**") == 0)
                {
                    ++i;
                    continue;
                }
                if (s[i] == '`')
                    continue;
                if (s[i] == '[')
                {
                    const size_t close = s.find("](", i);
                    const size_t end = close == std::string::npos ? std::string::npos : s.find(')', close);
                    if (close != std::string::npos && end != std::string::npos)
                    {
                        out += s.substr(i + 1, close - i - 1);
                        i = end;
                        continue;
                    }
                }
                out += s[i];
            }
            return out;
        }

        std::vector<std::string> TableCells(const std::string& line)
        {
            std::vector<std::string> cells;
            std::string cur;
            for (size_t i = 1; i < line.size(); ++i)
            {
                if (line[i] == '|')
                {
                    cells.push_back(Inline(Trim(cur)));
                    cur.clear();
                }
                else
                    cur += line[i];
            }
            return cells;
        }

        // A table's column widths from its texts, as stretch weights. ImGui itself takes them from what it drew the frame before: a table that has just
        // appeared was first drawn with other widths (those of the page before it, or equal ones) and jumped to its own a moment later. Columns whose texts fit
        // into an equal share get what they need, the others divide the rest (a longer text gets more, by its square root, so that the shorter one does not
        // become a narrow strip)
        const std::vector<float>& TableWeights(size_t key, const std::vector<std::vector<std::string>>& rows, size_t cols)
        {
            struct Entry { float FontSize = 0.0f, Width = 0.0f; std::vector<float> Needs, Weights; };
            static std::unordered_map<size_t, Entry> s_Tables;
            Entry& e = s_Tables[key];
            const float width = ImGui::GetContentRegionAvail().x - (float)cols * (ImGui::GetStyle().CellPadding.x * 2.0f + 1.0f);
            if (e.FontSize != ImGui::GetFontSize())
            {
                e.Needs.assign(cols, 1.0f);
                for (const auto& row : rows)
                    for (size_t c = 0; c < row.size(); ++c)
                        e.Needs[c] = std::max(e.Needs[c], std::ceil(ImGui::CalcTextSize(row[c].c_str()).x) + 1.0f);
                e.FontSize = ImGui::GetFontSize();
                e.Width = 0.0f;
            }
            if (e.Width != width)
            {
                e.Width = width;
                e.Weights = e.Needs;
                std::vector<bool> fits(cols, false);
                float rest = std::max(width, 1.0f);
                size_t open = cols;
                for (bool again = true; again && open > 0;)
                {
                    again = false;
                    const float share = rest / (float)open;
                    for (size_t c = 0; c < cols && !again; ++c)
                        if (!fits[c] && e.Needs[c] <= share)
                        {
                            fits[c] = again = true;
                            rest -= e.Needs[c];
                            --open;
                        }
                }
                float roots = 0.0f;
                for (size_t c = 0; c < cols; ++c)
                    roots += fits[c] ? 0.0f : std::sqrt(e.Needs[c]);
                for (size_t c = 0; c < cols; ++c)
                    if (!fits[c])
                        e.Weights[c] = rest * std::sqrt(e.Needs[c]) / roots;
            }
            return e.Weights;
        }
    }

    // Markdown wraps paragraphs, list items and notes over several source lines: join them into one logical line each, so the
    // page wraps them at the panel's width instead of breaking where the file breaks. Code blocks, tables, headings and new list
    // items start their own lines
    static std::vector<std::string> LogicalLines(const std::string& text)
    {
        std::vector<std::string> out;
        std::istringstream in(text);
        std::string line;
        bool code = false, joinable = false;
        auto startsBlock = [](const std::string& rest) {
            if (rest.rfind("#", 0) == 0 || rest.rfind("|", 0) == 0 || rest.rfind("```", 0) == 0 || rest.rfind("<!--", 0) == 0 ||
                rest.rfind("- ", 0) == 0 || rest.rfind("* ", 0) == 0)
                return true;
            size_t d = 0;
            while (d < rest.size() && std::isdigit((unsigned char)rest[d]))
                ++d;
            return d > 0 && d + 1 < rest.size() && rest[d] == '.' && rest[d + 1] == ' ';
        };
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.rfind("```", 0) == 0)
                code = !code, joinable = false;
            if (code || line.rfind("```", 0) == 0)
            {
                out.push_back(line);
                continue;
            }
            size_t indent = 0;
            while (indent < line.size() && line[indent] == ' ')
                ++indent;
            const std::string rest = line.substr(indent);
            if (rest.empty())
            {
                out.push_back(line);
                joinable = false;
                continue;
            }
            const bool note = rest.rfind("> ", 0) == 0;
            if (joinable && !out.empty() && !startsBlock(rest))
            {
                const bool prevNote = Trim(out.back()).rfind("> ", 0) == 0;
                if (note == prevNote)
                {
                    out.back() += " " + (note ? rest.substr(2) : rest);
                    continue;
                }
            }
            out.push_back(line);
            joinable = !(rest.rfind("#", 0) == 0 || rest.rfind("|", 0) == 0 || rest.rfind("<!--", 0) == 0);
        }
        return out;
    }

    void DrawMarkup(const std::string& text)
    {
        const std::vector<std::string> logical = LogicalLines(text);
        size_t next = 0;
        std::string line;
        bool code = false;
        std::string codeBlock;
        auto flushCode = [&]() {
            if (codeBlock.empty())
                return;
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.09f, 0.1f, 0.12f, 1.0f));
            // As high as its lines, with its own margins (with the page's 28 x 22 pixels it had a scrollbar for nothing); a line wider than the page scrolls
            // sideways instead of being cut off
            const ImVec2 margin(12.0f, 8.0f), size = ImGui::CalcTextSize(codeBlock.c_str());
            const bool wide = size.x + margin.x * 2.0f > ImGui::GetContentRegionAvail().x - 1.0f;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, margin);
            ImGui::BeginChild(ImGui::GetID(codeBlock.c_str()), ImVec2(-1, std::ceil(size.y) + margin.y * 2.0f + (wide ? ImGui::GetStyle().ScrollbarSize : 0.0f)),
                              ImGuiChildFlags_Borders, wide ? ImGuiWindowFlags_HorizontalScrollbar : ImGuiWindowFlags_None);
            ImGui::PopStyleVar();
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.72f, 0.86f, 1.0f, 1.0f));
            ImGui::TextUnformatted(codeBlock.c_str());
            ImGui::PopStyleColor();
            ImGui::EndChild();
            ImGui::PopStyleColor();
            codeBlock.clear();
        };
        std::vector<std::string> tableRows;
        int tableIndex = 0;
        auto flushTable = [&]() {
            if (tableRows.empty())
                return;
            std::vector<std::vector<std::string>> rows;
            size_t key = 0;   // of its text: another page's table never inherits this one's state
            for (const auto& r : tableRows)
            {
                key = key * 31 + std::hash<std::string>{}(r);
                const std::string t = Trim(r);
                if (t.find_first_not_of("|-: ") == std::string::npos)
                    continue;   // the separator under the header
                rows.push_back(TableCells(t));
            }
            tableRows.clear();
            size_t cols = 0;
            for (const auto& r : rows)
                cols = std::max(cols, r.size());
            if (rows.empty() || cols == 0)
                return;
            ImGui::PushID(tableIndex++);
            ImGui::PushID((int)(key ^ ((uint64_t)key >> 32)));
            const std::vector<float>& weights = TableWeights(key, rows, cols);
            if (ImGui::BeginTable("##mdtable", (int)cols, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
            {
                for (size_t c = 0; c < cols; ++c)
                    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, weights[c]);
                for (size_t r = 0; r < rows.size(); ++r)
                {
                    ImGui::TableNextRow();
                    for (size_t c = 0; c < cols; ++c)
                    {
                        ImGui::TableSetColumnIndex((int)c);
                        const std::string cell = c < rows[r].size() ? rows[r][c] : std::string();
                        if (r == 0)
                            ImGui::TextColored(ImVec4(0.55f, 0.75f, 1.0f, 1.0f), "%s", cell.c_str());
                        else
                            ImGui::TextWrapped("%s", cell.c_str());
                    }
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
            ImGui::PopID();
        };
        while (next < logical.size())
        {
            line = logical[next++];
            if (line.rfind("```", 0) == 0)
            {
                if (code)
                    flushCode();
                code = !code;
                continue;
            }
            if (code)
            {
                codeBlock += (codeBlock.empty() ? "" : "\n") + line;
                continue;
            }
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            // A table: consecutive "| a | b |" lines (also indented under a list item); the "|---|" line under the header is
            // skipped
            if (line.find_first_not_of(' ') != std::string::npos && line[line.find_first_not_of(' ')] == '|')
            {
                tableRows.push_back(line);
                continue;
            }
            flushTable();
            if (line.rfind("# ", 0) == 0 || line.rfind("## ", 0) == 0 || line.rfind("### ", 0) == 0)
            {
                const int level = line[1] == '#' ? (line[2] == '#' ? 3 : 2) : 1;
                ImGui::Spacing();
                ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * (level == 1 ? 1.25f : (level == 2 ? 1.12f : 1.0f)));
                ImGui::TextColored(level == 3 ? ImVec4(0.8f, 0.85f, 0.95f, 1.0f) : ImVec4(0.55f, 0.75f, 1.0f, 1.0f), "%s", Inline(line.substr((size_t)level + 1)).c_str());
                ImGui::PopFont();
                continue;
            }
            size_t indent = 0;
            while (indent < line.size() && line[indent] == ' ')
                ++indent;
            const std::string rest = line.substr(indent);
            if (rest.rfind("- ", 0) == 0 || rest.rfind("* ", 0) == 0)
            {
                if (indent)
                    ImGui::Indent(16.0f * (float)(indent / 2));
                ImGui::Bullet();
                ImGui::SameLine();
                ImGui::TextWrapped("%s", Inline(rest.substr(2)).c_str());
                if (indent)
                    ImGui::Unindent(16.0f * (float)(indent / 2));
                continue;
            }
            {
                size_t d = 0;
                while (d < rest.size() && std::isdigit((unsigned char)rest[d]))
                    ++d;
                if (d > 0 && d + 1 < rest.size() && rest[d] == '.' && rest[d + 1] == ' ')
                {
                    if (indent)
                        ImGui::Indent(16.0f * (float)(indent / 2));
                    ImGui::TextColored(ImVec4(0.55f, 0.75f, 1.0f, 1.0f), "%s", rest.substr(0, d + 1).c_str());
                    ImGui::SameLine();
                    ImGui::TextWrapped("%s", Inline(rest.substr(d + 2)).c_str());
                    if (indent)
                        ImGui::Unindent(16.0f * (float)(indent / 2));
                    continue;
                }
            }
            if (rest.rfind("> ", 0) == 0)
            {
                // A note: a coloured bar at the left
                const ImVec2 a = ImGui::GetCursorScreenPos();
                ImGui::Indent(12.0f);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.85f, 0.55f, 1.0f));
                ImGui::TextWrapped("%s", Inline(rest.substr(2)).c_str());
                ImGui::PopStyleColor();
                ImGui::Unindent(12.0f);
                const ImVec2 b = ImGui::GetItemRectMax();
                ImGui::GetWindowDrawList()->AddRectFilled(a, ImVec2(a.x + 3.0f, b.y), IM_COL32(240, 200, 90, 255));
                continue;
            }
            if (line.empty())
            {
                ImGui::Spacing();
                continue;
            }
            ImGui::TextWrapped("%s", Inline(line).c_str());
        }
        flushTable();
        flushCode();
    }

    void DrawApiReference(std::string& search)
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%s", search.c_str());
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##apisearch", ICON_FA_MAGNIFYING_GLASS "  Search functions (e.g. Raycast, Tilemap, Audio)", buf, sizeof(buf)))
            search = buf;
        std::string q = search;
        std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return (char)std::tolower(c); });

        // Grouped by category and sorted; built again only when the search text changes. Height: the row's height at the current width (0 = not
        // drawn yet), so that rows outside the visible part are skipped instead of laid out
        struct Row { const std::string* Name; const Scripting::NativeDoc* Doc; float Height; };
        static std::map<std::string, std::vector<Row>> s_Groups;
        static std::string s_Query = "\n";   // never a search text: the list is built on the first frame
        static size_t s_Total = 0;
        static float s_Width = 0.0f, s_FontSize = 0.0f;
        if (s_Query != q)
        {
            s_Groups.clear();
            s_Total = 0;
            for (const auto& [name, doc] : Scripting::GetNativeDocs())
            {
                if (!q.empty())
                {
                    std::string hay = name + " " + doc.Description + " " + doc.Category;
                    std::transform(hay.begin(), hay.end(), hay.begin(), [](unsigned char c) { return (char)std::tolower(c); });
                    if (hay.find(q) == std::string::npos)
                        continue;
                }
                s_Groups[doc.Category].push_back({ &name, &doc, 0.0f });
                ++s_Total;
            }
            for (auto& [cat, rows] : s_Groups)
                std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return *a.Name < *b.Name; });
            s_Query = q;
        }
        ImGui::TextDisabled("%zu functions", s_Total);
        ImGui::BeginChild("##apilist", ImVec2(0, 0), ImGuiChildFlags_None);
        const float width = ImGui::GetContentRegionAvail().x;
        if (width != s_Width || ImGui::GetFontSize() != s_FontSize)
        {
            for (auto& [cat, rows] : s_Groups)
                for (Row& row : rows) row.Height = 0.0f;
            s_Width = width;
            s_FontSize = ImGui::GetFontSize();
        }
        for (auto& [cat, rows] : s_Groups)
        {
            if (!ImGui::CollapsingHeader((cat + " (" + std::to_string(rows.size()) + ")").c_str(), q.empty() ? 0 : ImGuiTreeNodeFlags_DefaultOpen))
                continue;
            for (Row& row : rows)
            {
                const float top = ImGui::GetCursorPosY();
                const ImVec2 at = ImGui::GetCursorScreenPos();
                if (row.Height > 0.0f && !ImGui::IsRectVisible(at, ImVec2(at.x + 1.0f, at.y + row.Height)))
                {
                    ImGui::Dummy(ImVec2(0.0f, row.Height - ImGui::GetStyle().ItemSpacing.y));
                    continue;
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.72f, 0.86f, 1.0f, 1.0f));
                ImGui::TextWrapped("%s", row.Doc->Signature);
                ImGui::PopStyleColor();
                ImGui::Indent(14.0f);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.72f, 0.76f, 1.0f));
                ImGui::TextWrapped("%s", row.Doc->Description);
                ImGui::PopStyleColor();
                ImGui::Unindent(14.0f);
                ImGui::Spacing();
                row.Height = ImGui::GetCursorPosY() - top;
            }
        }
        ImGui::EndChild();
    }
}
