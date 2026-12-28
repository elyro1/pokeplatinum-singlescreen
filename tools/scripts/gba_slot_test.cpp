#include <nitro.h>
#include <simulator/sim_ctrdg.h>

#include <cassert>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using Bytes = std::vector<u8>;

static Bytes Read(const fs::path &path)
{
    std::ifstream input(path, std::ios::binary);
    assert(input);
    return Bytes(std::istreambuf_iterator<char>(input), {});
}

static void Write(const fs::path &path, const Bytes &data)
{
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), data.size());
    out.close();
    assert(out);
}

int main()
{
    fs::create_directory("ctrdg");
    const char *gba = "ctrdg/test.sav";
    const char *card = "save2.bin";
    Bytes rom(512, 0x5a), original(131072), sector(4096, 0xd7), ds(524288, 0x55);
    for (size_t i = 0; i < original.size(); i++) original[i] = i / 4096;
    Write("ctrdg/test.gba", rom);
    SIM::Slot2::Init("");
    assert(!CTRDG_IsExisting());
    SIM::Slot2::Init("../test.gba");
    assert(!CTRDG_IsExisting());
    SIM::Slot2::Init("test.gba");
    assert(CTRDG_IsAgbCartridge() && CTRDG_GetAgbGameCode() == 0x5a5a5a5a);
    u32 value;
    assert(CTRDG_CpuCopy32(reinterpret_cast<void *>(0x080001fc), &value, 4));
    assert(!CTRDG_CpuCopy32(reinterpret_cast<void *>(0x080001fc), &value, 8));
    assert(!SIM_CTRDG_LoadFlash() && !fs::exists(gba));
    for (size_t size : {65536, 131071, 131073}) {
        Write(gba, Bytes(size));
        assert(!SIM_CTRDG_LoadFlash());
        assert(CTRDG_WriteAgbFlashSector(1, sector.data()) != 0 && fs::file_size(gba) == size);
    }

    Write(gba, original);
    assert(SIM_CTRDG_LoadFlash());
    assert(!SIM_CTRDG_ReadFlash(0, UINT32_MAX, &value, 1));
    assert(!SIM_CTRDG_ReadFlash(31, 4095, &value, 2));
    assert(CTRDG_WriteAgbFlashSector(32, sector.data()) != 0);
    assert(CTRDG_WriteAndVerifyAgbFlash(1, sector.data(), 4097) != 0);
    assert(!fs::exists("ctrdg/test.sav.slot2-1.bak"));
    // The game used to request just four bytes of verification. Check the entire file.
    assert(CTRDG_WriteAndVerifyAgbFlash(19, sector.data(), 4) == 0);
    assert(Read("ctrdg/test.sav.slot2-1.bak") == original);
    Bytes expected = original;
    std::copy(sector.begin(), sector.end(), expected.begin() + 19 * 4096);
    assert(Read(gba) == expected);
    sector.back() ^= 1;
    assert(CTRDG_VerifyAgbFlash(19, sector.data(), 4096) != 0);
    CTRDG_ReadAgbFlash(19, 4092, reinterpret_cast<u8 *>(&value), 4);
    assert(value == 0xd7d7d7d7);

    Write(card, ds);
    // A dangling symlink makes exclusive creation of the second backup fail.
    fs::create_symlink("missing", "save2.bin.slot2-2.bak");
    assert(!SIM_CTRDG_BeginSave(card));
    assert(!fs::exists("missing") && !fs::exists("ctrdg/test.sav.slot2.tmp"));
    assert(Read(card) == ds && Read(gba) == expected);
    fs::remove("save2.bin.slot2-2.bak");
    Write("save2.bin.slot2-2.bak", Bytes(4));
    auto temp = SIM_CTRDG_BeginSave(card);
    assert(temp && !SIM_CTRDG_BeginSave(card));
    Write(temp, Bytes(ds.size(), 0xaa));
    assert(CTRDG_WriteAgbFlashSector(31, sector.data()) == 0);
    assert(Read(card) == ds && Read(gba) == expected);
    assert(Read("save2.bin.slot2-2.bak") == Bytes(4));
    assert(Read("save2.bin.slot2-3.bak") == ds && Read("ctrdg/test.sav.slot2-3.bak") == expected);
    Write("ctrdg/test.sav.slot2.tmp", original);
    assert(!SIM_CTRDG_EndSave(TRUE));
    assert(Read(card) == ds && Read(gba) == expected);

    // Refuse to overwrite changes made by another emulator, even after staging.
    assert(SIM_CTRDG_BeginSave(card));
    Write(gba, original);
    assert(!SIM_CTRDG_EndSave(TRUE));
    assert(!SIM_CTRDG_BeginSave(card));
    assert(Read(card) == ds && Read(gba) == original);
    assert(SIM_CTRDG_LoadFlash());
    Write("ctrdg/test.sav.slot2.tmp", Bytes(4));
    assert(!SIM_CTRDG_BeginSave(card));
    assert(Read("ctrdg/test.sav.slot2.tmp") == Bytes(4));
    fs::remove("ctrdg/test.sav.slot2.tmp");

    temp = SIM_CTRDG_BeginSave(card);
    assert(temp);
    ds[0] = 0x33;
    Write(temp, ds);
    assert(CTRDG_WriteAgbFlashSector(0, sector.data()) == 0);
    assert(CTRDG_WriteAgbFlashSector(31, sector.data()) == 0);
    assert(SIM_CTRDG_EndSave(TRUE));
    std::copy(sector.begin(), sector.end(), original.begin());
    std::copy(sector.begin(), sector.end(), original.end() - 4096);
    assert(Read(gba) == original && Read(card) == ds);
}
