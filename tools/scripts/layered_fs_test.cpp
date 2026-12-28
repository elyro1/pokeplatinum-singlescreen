#include <nitro.h>
#include <simulator/sim_layered_fs.h>

#include <cassert>
#include <cstdlib>
#include <fstream>

namespace fs = std::filesystem;
using namespace SIM::LayeredFS;

extern "C" void SIM_ShowRomExtractionDialog() { std::abort(); }
// PC file reads must return before reaching the DS command queue.
extern "C" OSIntrMode OS_DisableInterrupts() { std::abort(); }
extern "C" OSIntrMode OS_RestoreInterrupts(OSIntrMode) { std::abort(); }
extern "C" void OS_SleepThread(OSThreadQueue *) { std::abort(); }
extern "C" BOOL FSi_ExecuteSyncCommand(FSFile *) { std::abort(); }

static std::string Read(const char *path)
{
    FSFile file = {};
    FS_InitFile(&file);
    assert(FS_OpenFile(&file, path));
    std::string bytes(FS_GetLength(&file), '\0');
    assert(!bytes.empty());
    assert(FS_SeekFile(&file, 1, FS_SEEK_SET));
    char second;
    assert(FS_ReadFile(&file, &second, 1) == 1);
    assert(FS_SeekFile(&file, 0, FS_SEEK_SET));
    assert(FS_ReadFile(&file, bytes.data(), bytes.size()) == (s32)bytes.size());
    assert(second == bytes[1]);
    assert(FS_CloseFile(&file));
    return bytes;
}

int main()
{
    fs::create_directory("graphic");
    std::ofstream("graphic/test.narc") << "base";
    const char *path = "rom:/Graphic/TEST.narc";
    Init(true);
    assert(FileCount() == 0 && Read(path) == "base");
    assert(!fs::exists("mods") && !fs::exists("mods.csv"));

    fs::create_directories("mods/A/graphic");
    fs::create_directories("mods/B, blue/Graphic");
    std::ofstream("mods/A/graphic/test.narc") << "first";
    std::ofstream("mods/B, blue/Graphic/Test.narc", std::ios::binary).write("b\0\r\n", 4);
    fs::create_symlink(fs::absolute("graphic/test.narc"), "mods/A/link");
    Init(false);
    assert(Read(path) == "base");
    Init(true);
    assert(FileCount() == 1 && Read(path) == "first");
    assert(Read("./graphic\\test.narc") == "first");
    assert(!SIM_LayeredFS_Open("../graphic/test.narc"));
    assert(!SIM_LayeredFS_Open("link"));

    auto mods = Discover();
    assert(mods.size() == 2 && mods[0].name == "A");
    std::swap(mods[0], mods[1]);
    assert(Save(mods));
    assert(Read(path) == "first"); // No live switch under cached archives.
    Init(true);
    assert(Read(path) == std::string("b\0\r\n", 4));
    mods[0].enabled = false;
    assert(Save(mods));
    Init(true);
    assert(Read(path) == "first");

    std::ofstream("mods.csv") << "#folder name,enabled\r\n../outside,1\r\nB, blue,1\r\nA,1\r\nA,0\r\n";
    Init(true);
    assert(Discover().size() == 2 && Read(path)[0] == 'b');
    fs::remove("mods/B, blue/Graphic/Test.narc");
    assert(Read(path) == "first");
    fs::remove("mods/A/graphic/test.narc");
    assert(Read(path) == "base");
    puts("PASS: LayeredFS opt-in, binary reads, priority, persistence, path handling and fallback");
}
