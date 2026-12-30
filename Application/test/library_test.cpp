// Names and pictures of games, with a made-up SD card ("make test")
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <zlib.h>
#include "nx/Library.hpp"
#include "nx/Sessions.hpp"

static const std::string root = "/tmp/library_test_sd", JPG = "\xFF\xD8picture";

static void put(const std::string & path, const std::string & text) {
    std::filesystem::create_directories(std::filesystem::path(root + path).parent_path());
    std::ofstream(root + path, std::ios::binary) << text;
}
static std::string le(uint64_t n, int bytes) {
    std::string s;
    for (; bytes-- > 0; n >>= 8) s += static_cast<char>(n);
    return s;
}
static std::string nacp(const std::string & english, const std::string & spanish, bool packed) {
    std::string names(32 * 0x300, 0), out(0x4000, 0);
    names.replace(0, english.size(), english);
    names.replace(6 * 0x300, spanish.size(), spanish);
    if (!packed) return out.replace(0, 0x3000, names, 0, 0x3000);
    std::string z(0x3000, 0);
    z_stream s = {};
    assert(deflateInit2(&s, 9, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY) == Z_OK);
    s.next_in = reinterpret_cast<Bytef *>(&names[0]), s.avail_in = names.size();
    s.next_out = reinterpret_cast<Bytef *>(&z[0]), s.avail_out = z.size();
    assert(deflate(&s, Z_FINISH) == Z_STREAM_END);
    out.replace(0, 2, le(s.total_out, 2)), out.replace(2, s.total_out, z, 0, s.total_out);
    deflateEnd(&s);
    out[0x3215] = 1;
    return out;
}
static std::string npdm(uint64_t id) {
    std::string s(0x100, 0);
    return s.replace(0, 4, "META").replace(0x70, 4, le(0x80, 4)).replace(0x80, 4, "ACI0").replace(0x90, 8, le(id, 8));
}
static std::string fact(int type, const std::string & data) { return le(type, 4) + le(data.size(), 4) + data; }
static std::string nup(uint64_t id, const std::string & facts) {
    std::string toc = std::string("TOC\1", 4) + le(1, 4) + std::string(0x28, 0) + le(id, 8) + std::string(0x18, 0) + le(0x80 + 0x70, 8) + le(facts.size(), 4) + std::string(0x14, 0);
    assert(toc.size() == 0x70);
    std::string head = std::string("NUP\1", 4) + le(0x10080, 4) + le(0x80, 8) + le(toc.size(), 8);
    head.resize(0x80, 0);
    return head.replace(0x48, 4, le(1, 4)) + toc + facts;
}

int main() {
    std::filesystem::remove_all(root);
    put("/switch/NX-Activity-Log/launches.tsv", "");      // (made by collectLaunches, before)
    const std::string facts = fact(1, npdm(0x0400000000AA0000)) + fact(2, nacp("World", "Mundo", true)) + fact(3, JPG + "nup");
    put("/roms/sub/whatever.nup", nup(0x0400000000010000, facts));
    put("/roms/noid.nup", nup(0, facts));
    put("/roms/texts.nup", nup(0x0400000000020000, fact(1, npdm(1)) + fact(5, "From text")));
    put("/roms/broken.nup", nup(0x0400000000030000, facts).substr(0, 0x200));
    put("/roms/Old Game [0100000000040000][v0].nsp", "x");
    put("/roms/Old Game [0100000000040800][v5].nsp", "x");
    put("/roms/fold/exefs/main.npdm", npdm(0x0100000000050000));
    put("/roms/fold/control.nacp", nacp("Folder", "Carpeta", false));
    put("/roms/fold/control/icon_Spanish.dat", JPG + "dat");
    put("/roms/fold/romfs/x.nup", nup(0x0400000000060000, facts));
    put("/nx2-flow/menu.cfg", "style=x\ngames=/roms\n");
    put("/nx2-flow/cache/0100000000070000.nspfacts", "size=1\ntitle=Known\n");
    put("/nx2-flow/covers/ids.txt", "0100000000070000=ABCDE\n");
    put("/nx2-flow/covers/ABCDE.png", "\x89PNG...");
    put("/switch/NUPlay/folders.txt", "PSP\t/psp\n");
    put("/psp/Racer/EBOOT.PBP", "x");
    put("/psp/Racer/cover.jpg", JPG + "psp");
    put("/switch/GAMES/Port.nup", nup(0, facts));
    put("/switch/GAMES/Switch1/Two.nuplay/info.txt", "title=Two parts\n");
    put("/switch/GAMES/Switch1/Two.nuplay/icon.jpg", JPG + "two");

    auto find = [](uint64_t id, const std::string & name = "", const std::string & cover = "") {
        return NX::Library(root, 6).find(id, "", name, cover);
    };
    auto emulated = [](const std::string & key, const std::string & name) {
        return NX::Library(root, 6).find(NX::keyToTitleID(key), key, name, "/nowhere/x");
    };
    // An ID noted as a name, and the name of a file: the game's own takes their place, in the console's language
    NX::GameInfo g = find(0x0400000000010000, "0400000000010000", "/nx2-flow/cache/0400000000010000");
    assert(g.name == "Mundo" && g.image == JPG + "nup");
    assert(find(0x0400000000AA0000, "noid", "/switch/GAMES/covers/noid").name == "Mundo");
    assert(find(0x0400000000020000).name == "From text");
    g = find(0x0100000000050000);
    assert(g.name == "Carpeta" && g.image == JPG + "dat");
    g = find(0x0100000000040000);
    assert(g.name == "Old Game" && g.image.empty());
    g = find(0x0100000000070000);
    assert(g.name == "Known" && g.image == "\x89PNG...");
    // A good name stays, though the picture has to be looked for
    g = find(0x0400000000010000, "My name");
    assert(g.name == "My name" && g.image == JPG + "nup");
    // Damaged, inside another game, or nowhere
    assert(find(0x0400000000030000).image.empty() && find(0x0400000000060000).name.empty());
    assert(find(0x0100000000090000).name.empty() && find(0x0100000000090000, "Gone [x]", "/a/b").name == "Gone");
    // Emulators, and NUPlay's games without an ID
    g = emulated("PSP:Racer/EBOOT.PBP", "EBOOT");
    assert(g.name == "Racer" && g.image == JPG + "psp");
    g = emulated("NX2:Port.nup", "NX2:Port.nup");
    assert(g.name == "Mundo" && g.image == JPG + "nup");
    g = emulated("NX1:Switch1/Two.nsp.001", "");
    assert(g.name == "Two parts" && g.image == JPG + "two");
    assert(emulated("GBA:Star.gba", "GBA:Star.gba").name == "Star");
    // Remembered once the game is deleted
    std::filesystem::remove_all(root + "/roms");
    g = find(0x0400000000010000);
    assert(g.name == "Mundo" && g.image == JPG + "nup");
    std::filesystem::remove_all(root);
    puts("library: ok");
}
