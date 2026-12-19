// UI geometry, command routing and text entry need no maps, textures or window.
#include "platform/editor_layout.hpp"
#include "platform/ui_line.hpp"
#include "platform/map_library.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

using namespace d2k;
namespace chrome = platform::editor_ui;
namespace {
int errors = 0;
#define CHECK(ok)                                                                                                                            \
    do {                                                                                                                                     \
        if (!(ok)) {                                                                                                                         \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #ok);                                                                    \
            ++errors;                                                                                                                        \
        }                                                                                                                                    \
    } while (false)

void geometry() {
    for (auto size : {std::pair{640, 480},
                      {800, 600},
                      {900, 506},
                      {1024, 640},
                      {1280, 720},
                      {1440, 900},
                      {1920, 1080},
                      {2560, 1440},
                      {3440, 1440},
                      {3456, 2234},
                      {7680, 4320}}) {
        const auto [width, height] = size;
        for (bool issues : {false, true}) {
            auto w = chrome::workspace(width, height, issues);
            auto view = w.viewport;
            CHECK(view.w >= width * .39f);
            CHECK(view.h >= height * .48f);
            CHECK(w.left.w >= 130 && w.right.w >= 148);
            CHECK(w.overview.w > 92 && w.overview.h > 64);
            CHECK(w.right.contains(w.overview.x, w.overview.y));
            CHECK(w.overview.x + w.overview.w <= width);
            CHECK(w.overview.y + w.overview.h <= w.footer.y);
            CHECK(w.palette.y + w.palette.h <= w.overview.y);
            CHECK(w.palette.h >= height * .28f);
            CHECK((w.issues.h > 0) == issues);
            const auto layout = w.layout();
            CHECK(layout.viewport.x == view.x && layout.viewport.w == view.w);
            CHECK(layout.overview.y == w.overview.y && layout.overview.h == w.overview.h);
            // A pointer should always reach exactly one owner, even on a shared edge.
            for (float x : {0.f, view.x - 1, view.x, view.x + view.w - 1, view.x + view.w, float(width - 1)})
                for (float y : {0.f, view.y - 1, view.y, view.y + view.h - 1, view.y + view.h, w.footer.y, float(height - 1)}) {
                    int hits = int(view.contains(x, y));
                    for (auto panel : layout.panels) hits += int(panel.contains(x, y));
                    CHECK(hits == 1);
                }
        }
    }
}

void controls() {
    using A = editor::EditorAction;
    auto model = editor::fakeModel("workspace");
    CHECK(!model.tools.empty() && model.actions.size() == 10);
    for (const auto& a : model.actions) CHECK(chrome::command(a.id) != A::None);
    CHECK(chrome::command(1000) == A::New && chrome::command(1007) == A::Test);
    CHECK(chrome::command(1008) == A::Close && chrome::command(1009) == A::Generate);
    CHECK(chrome::command(999) == A::None && chrome::command(1111) == A::None);
    CHECK(chrome::dialogCancel(editor::fakeModel("unsaved").dialog) == 1101);
    // Escape must never silently discard the recovery copy.
    CHECK(chrome::dialogCancel(editor::fakeModel("recover").dialog) == 0);
    CHECK(chrome::dialogCancel(editor::fakeModel("error").dialog) == 1101);
    CHECK(chrome::dialogAccept(editor::fakeModel("browser").dialog) == 1100);
    // A mission cannot use the experimental format. Keyboard confirmation
    // and the Create button must agree, including a width still being typed.
    auto create = editor::fakeModel("new-map").dialog;
    // (by id: the New map dialog also has a size preset row since editorfix-007)
    auto field = [&](editor::ItemId id) -> editor::Field& {
        for (auto& f : create.fields)
            if (f.id == id) return f;
        return create.fields.front();
    };
    for (auto& field : create.fields)
        if (field.kind == editor::Field::Int) field.hi = 1024;
    CHECK(chrome::mapClass(create) == chrome::MapClass::Classic);
    CHECK(chrome::mapClass(create, 600, "255") == chrome::MapClass::Extended);
    field(editor::EditorCore::kFieldNewKind).value = 1;
    CHECK(chrome::mapClass(create, 601, "256") == chrome::MapClass::Invalid);
    field(editor::EditorCore::kFieldNewWidth).value = 512;
    CHECK(chrome::dialogAccept(create) == 0);
    field(editor::EditorCore::kFieldNewKind).value = 0;
    CHECK(chrome::mapClass(create) == chrome::MapClass::Experimental);
    CHECK(chrome::dialogAccept(create) == 1100);
    // A wheel notch must leave 1:1, even in the pixel-aligned preset.
    for (float z : {.05f, .125f, .5f, 1.f, 2.f, 3.f}) {
        const auto higher = chrome::zoom(z, 1.15f, false, .05f);
        CHECK(higher > z);
        if (higher >= 1) CHECK(higher == std::round(higher));
        CHECK(chrome::zoom(higher, 1.f / 1.15f, false, .05f) < higher);
    }
    CHECK(chrome::zoom(1, 1.15f, true) > 1 && chrome::zoom(1, 1.15f, true) < 2);
    CHECK(chrome::zoom(4, 2, false) == 4);
    CHECK(chrome::zoom(.125f, .25f, false) == .125f);

    auto d = editor::fakeModel("unsaved").dialog;
    d.buttons.front().enabled = false;
    CHECK(chrome::dialogAccept(d) == 0);
    editor::Field f;
    f.kind = editor::Field::Int;
    f.lo = 16;
    f.hi = 1024;
    f.value = 96;
    CHECK(chrome::integer(f, "031") == 31);
    CHECK(chrome::integer(f, "1040") == 1024);
    CHECK(chrome::integer(f, "7") == 16);
    CHECK(chrome::integer(f, "-") == 96);
    CHECK(chrome::integer(f, "99e7") == 96);
    CHECK(chrome::integer(f, "99999999999999999999999999") == 96);
    CHECK(chrome::substitute("%s - %s", {"map%s", "2"}) == "map%s - 2");
    CHECK(chrome::substitute("100% of %s", {"a"}) == "100% of a");
}

void library() {
    platform::Catalog data;
    platform::SkirmishMap stock;
    stock.file = "2PLAY1.MAP";
    stock.stem = "2PLAY1";
    data.skirmish.push_back(stock);
    auto make = [](const char* stem, bool share, bool mission = false) {
        platform::UserMap m;
        m.name = m.stem = stem;
        m.dir = "scratch/" + m.stem;
        m.width = m.height = 64;
        m.players = 2;
        m.starts = 8;
        m.shareable = share;
        m.checkedMapHash = 122;
        m.mission = mission;
        return m;
    };
    platform::MapLibrary lib;
    lib.assign(data, {make("P1", true), make("M1", true, true), make("P2", false), make("M2", false, true), make("2play1", true)});
    CHECK(data.skirmish.size() == 1 && lib.skirmish.size() == 3 && lib.missions.size() == 2);
    CHECK(lib.skirmish[1].maxPlayers == 2 && lib.skirmish[1].info.starts == 8);
    CHECK(lib.skirmish[0].file == "2PLAY1.MAP" && !lib.package("2PLAY1.MAP", false));
    CHECK(lib.package("P1.MAP", false, true) && !lib.package("P1.MAP", true));
    CHECK(lib.package("P2.MAP", false) && !lib.package("P2.MAP", false, true));
    CHECK(lib.package("M1.MAP", true, true) && !lib.package("M1.MAP", false));
    CHECK(lib.package("M2.MAP", true) && !lib.package("M2.MAP", true, true));
    const auto allowed = lib.hosted();
    CHECK(allowed.size() == 2);
    formats::ContentManifest manifest;
    manifest.complete = true;
    formats::ContentFile dataFile;
    dataFile.name = "map";
    dataFile.origin = formats::ContentOrigin::Community;
    dataFile.hash = 122;
    manifest.files.push_back(dataFile);
    for (const auto& item : allowed) {
        CHECK((item.file == "P1.MAP" && !item.mission) || (item.file == "M1.MAP" && item.mission));
        CHECK(item.matches(manifest));
        manifest.files[0].hash++;
        CHECK(!item.matches(manifest));
        manifest.files[0].hash--;
        manifest.complete = false;
        CHECK(!item.matches(manifest));
        manifest.complete = true;
    }
    // Reloading after a delete or a language change replaces the snapshot.
    lib.assign(data, {});
    CHECK(lib.skirmish.size() == 1 && lib.missions.empty() && !lib.package("P1.MAP", false));
}

void typing() {
    platform::LineEdit e;
    e.start("AB");
    e.move(-1);
    e.insert("中");
    CHECK(e.value == "A中B");
    e.move(-1);
    e.erase(false);
    CHECK(e.value == "AB" && e.caret == 1);
    e.insert("ï👁");
    CHECK(e.value == "Aï👁B");
    e.erase(true);
    CHECK(e.value == "AïB");
    e.move(-1, true);
    CHECK(e.selection() == "ï");
    e.insert("Я");
    CHECK(e.value == "AЯB" && e.selection().empty());
    e.all();
    e.insert("双峰\n Север\r\t");
    CHECK(e.value == "双峰 Север");
    e.jump(1);
    CHECK(e.caret == 0);
    e.jump(e.value.size());
    e.move(-1);
    e.move(-1, true);
    CHECK(e.selection() == "е");
    e.start("1234", 5);
    e.insert("中5");
    CHECK(e.value == "1234");
    e.insert("5");
    CHECK(e.value == "12345");
    e.move(1);
    e.erase(false);
    CHECK(e.value == "12345");
    e.all();
    e.erase(true);
    CHECK(e.value.empty());
    // A long pasted name and a mixed-script name should use the same boundaries
    // for pointer placement and drawing. A continuation byte is never a cursor.
    int calls = 0;
    auto measure = [&](const std::string& str) {
        ++calls;
        return float(str.size()) * 10;
    };
    e.start("B中àD");
    CHECK(e.closest(0, measure) == 0 && e.closest(9, measure) == 1);
    CHECK(e.closest(21, measure) == 1 && e.closest(28, measure) == 4);
    CHECK(e.closest(60, measure) == 6 && e.closest(98, measure) == 7);
    CHECK(e.closest(-30, measure) == 0);
    calls = 0;
    e.start(std::string(4096, 'a'));
    CHECK(e.closest(9015, measure) == 902 && calls <= 18);
    e.start("");
    CHECK(e.closest(23, measure) == 0);
}
}  // namespace
int main() {
    geometry();
    controls();
    library();
    typing();
    std::printf("Editor controls and layout: %d failures\n", errors);
    return errors ? 1 : 0;
}
