// Exercise the real WVR callbacks and graphics commands without a game or GL window.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <nitro.h>
#include <nitro/wvr/common/wvr_common.h>
#include <nitro/wvr/ARM9/wvr.h>
#include <simulator/g3_handler.h>
// Keep the private fog and texture paths out of the public SDK interface.
#include "../../subprojects/libntr/libraries/sim/src/g3_draw.cpp"

// Register storage is supplied by the production sim_vars.c implementation.
extern G3SIM_MatrixStack_t s_projectionStack;
extern G3SIM_MatrixStack_t s_positionStack;
extern G3SIM_MatrixStack_t s_vectorStack;
extern G3SIM_MatrixStack_t s_textureStack;

static int pxiInitCalls, callbackCalls, arm7Calls;
static void *expectedArg;

extern "C" void PXI_Init(void) { ++pxiInitCalls; }
extern "C" BOOL PXI_IsCallbackReady(int, PXIProc) { ++arm7Calls; return FALSE; }
extern "C" int PXI_SendWordByFifo(int, uPtr, BOOL) { ++arm7Calls; return -1; }
// Keep the original hardware fallback linkable so this test also detects a
// regression to that path. Native startup/shutdown must never call these.
extern "C" void PXI_SetFifoRecvCallback(int, PXIFifoCallback) { std::abort(); }
extern "C" OSIntrMode OS_DisableInterrupts(void) { std::abort(); }
extern "C" OSIntrMode OS_RestoreInterrupts(OSIntrMode) { std::abort(); }
extern "C" void OSi_UnlockVram(u16, u16) { std::abort(); }

static void Completed(void *arg, WVRResult result)
{
    assert(arg == expectedArg);
    assert(result == WVR_RESULT_SUCCESS);
    ++callbackCalls;
}

static void TestWireless()
{
    int context = 42;
    // Repeat with and without arguments and callbacks to expose stale state.
    for (void *arg : { static_cast<void *>(nullptr), static_cast<void *>(&context) }) {
        expectedArg = arg;
        for (int repeat = 0; repeat < 3; ++repeat) {
            int before = callbackCalls;
            assert(WVR_StartUpAsync(GX_VRAM_ARM7_128_D, Completed, arg) == WVR_RESULT_OPERATING);
            assert(callbackCalls == before + 1);
            assert(WVR_TerminateAsync(Completed, arg) == WVR_RESULT_OPERATING);
            assert(callbackCalls == before + 2);
            assert(WVR_TerminateAsync(nullptr, arg) == WVR_RESULT_OPERATING);
            assert(WVR_StartUpAsync(GX_VRAM_ARM7_128_D, nullptr, arg) == WVR_RESULT_OPERATING);
            assert(callbackCalls == before + 2);
        }
    }
    assert(pxiInitCalls == 24);
    assert(arm7Calls == 0);
}

static MtxFx44 Fixture(int seed)
{
    MtxFx44 matrix = {};
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 4; ++col)
            matrix.m[row][col] = (seed + row * 4 + col) * FX32_ONE;
    return matrix;
}

static void Load(GXMtxMode mode, MtxFx44 matrix)
{
    G3SIM_MtxMode(mode);
    G3SIM_MtxLoad44(&matrix);
}

static void Expect(const G3SIM_Matrix_t &actual, const MtxFx44 &expected)
{
    assert(std::memcmp(actual.nums, expected.m, sizeof(expected)) == 0);
}

static MtxFx44 RotatedAndScaled(MtxFx44 original)
{
    // A quarter-turn around Z followed by a Z scale of two: row 0 = -old
    // row 1, row 1 = old row 0, row 2 doubles, and translation stays intact.
    MtxFx44 result = original;
    for (int col = 0; col < 4; ++col) {
        result.m[0][col] = -original.m[1][col];
        result.m[1][col] = original.m[0][col];
        result.m[2][col] = 2 * original.m[2][col];
    }
    return result;
}

static void TestMatrices()
{
    for (GXMtxMode mode : { GX_MTXMODE_PROJECTION, GX_MTXMODE_POSITION,
                           GX_MTXMODE_POSITION_VECTOR, GX_MTXMODE_TEXTURE }) {
        MtxFx44 projection = Fixture(1), position = Fixture(21);
        MtxFx44 vector = Fixture(41), texture = Fixture(61);
        Load(GX_MTXMODE_PROJECTION, projection);
        Load(GX_MTXMODE_POSITION_VECTOR, vector);
        // A position-only load makes position and vector deliberately differ.
        Load(GX_MTXMODE_POSITION, position);
        Load(GX_MTXMODE_TEXTURE, texture);

        MtxFx33 transform = {};
        transform._01 = -FX32_ONE;
        transform._10 = FX32_ONE;
        transform._22 = 2 * FX32_ONE;
        G3SIM_MtxMode(mode);
        G3SIM_MtxMult33(&transform);
        if (mode == GX_MTXMODE_PROJECTION) projection = RotatedAndScaled(projection);
        if (mode == GX_MTXMODE_POSITION || mode == GX_MTXMODE_POSITION_VECTOR)
            position = RotatedAndScaled(position);
        if (mode == GX_MTXMODE_POSITION_VECTOR) vector = RotatedAndScaled(vector);
        if (mode == GX_MTXMODE_TEXTURE) texture = RotatedAndScaled(texture);

        G3SIM_MtxMode(GX_MTXMODE_PROJECTION);
        G3SIM_MtxStore(0);
        G3SIM_MtxMode(GX_MTXMODE_POSITION_VECTOR);
        G3SIM_MtxStore(0);
        G3SIM_MtxMode(GX_MTXMODE_TEXTURE);
        G3SIM_MtxStore(0);
        Expect(s_projectionStack.mtxs[0], projection);
        Expect(s_positionStack.mtxs[0], position);
        Expect(s_vectorStack.mtxs[0], vector);
        Expect(s_textureStack.mtxs[0], texture);

        // Non-texture commands must update clip/vector readback, while texture
        // commands leave it alone. The last load before the multiply was texture.
        MtxFx44 clip = {};
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col)
                for (int k = 0; k < 4; ++k)
                    clip.m[row][col] += FX_Mul(position.m[row][k], projection.m[k][col]);
        assert(std::memcmp((const void *)&s_reg_G3X_CLIPMTX_RESULT_0, &clip, sizeof(clip)) == 0);
        MtxFx33 vectorResult = {};
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                vectorResult.m[row][col] = vector.m[row][col];
        assert(std::memcmp((const void *)&s_reg_G3X_VECMTX_RESULT_0, &vectorResult, sizeof(vectorResult)) == 0);
    }
}

static void TestFog()
{
    static bool uploaded;
    glGetUniformLocation = [](GLuint, const GLchar *name) { return !strcmp(name, "fogColor") ? 1 : 0; };
    glProgramUniform1i = [](GLuint, GLint, GLint) {};
    glProgramUniform1fv = [](GLuint, GLint, GLsizei, const GLfloat *) {};
    glProgramUniform4f = [](GLuint, GLint loc, GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
        assert(loc == 1 && r == 1.0f && g == 0.0f && b == 16.0f / 31.0f && a == 1.0f);
        uploaded = true;
    };
    g3_fog_state_t fog = {};
    fog.enabled = 1;
    fog.color = GX_RGB(31, 0, 16) | (31u << 16);
    G3SIM_ApplyFog(fog);
    assert(uploaded);
}

static void TestTextureBanks()
{
    s_SIM_GXVRamTex = GX_VRAM_TEX_NONE;
    s_SIM_GXVRamTexPltt = GX_VRAM_TEXPLTT_0123_E;
    s_texImageParam = {};
    s_texImageParam.textureSSize = s_texImageParam.textureTSize = 8;
    for (auto format : { GX_TEXFMT_DIRECT, GX_TEXFMT_PLTT16, GX_TEXFMT_COMP4x4 }) {
        s_texImageParam.textureFormat = format;
        for (u32 offset : { 0u, 32u }) {
            s_texImageParam.textureOffset = offset;
            assert(G3SIM_AcquireTexture() == nullptr);
        }
    }

    // Extended texels can be independent of VRAM, compressed indices cannot.
    s_texImageParam.textureOffset = 0x80000;
    s_texImageParam.textureFormat = GX_TEXFMT_COMP4x4;
    assert(G3SIM_AcquireTexture() == nullptr);
    s_texImageParam.textureFormat = GX_TEXFMT_DIRECT;
    // The address fits in extended storage but the full 8x8 texture does not.
    s_texImageParam.textureOffset = 4 * 1024 * 1024 - 8;
    assert(G3SIM_AcquireTexture() == nullptr);
    s_texImageParam.textureOffset = 0x80000;
    glGenTextures = [](GLsizei, GLuint *id) { *id = 1; };
    glActiveTexture = [](GLenum) {};
    glBindTexture = [](GLenum, GLuint) {};
    glTexParameteri = [](GLenum, GLenum, GLint) {};
    glTexImage2D = [](GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *) {};
    G3Texture *extended = G3SIM_AcquireTexture();
    assert(extended && extended->source.size() == 8 * 8 * 2);
    std::vector<SIM::G3::TextureInfo> snapshot;
    SIM::G3::InspectTextures(snapshot);
    assert(snapshot.size() == 1 && snapshot[0].id == extended->id);
    assert(snapshot[0].width == 8 && snapshot[0].height == 8 && snapshot[0].format == GX_TEXFMT_DIRECT);
    assert(snapshot[0].sourceBytes == 128 && snapshot[0].paletteBytes == 0);
    const auto first = snapshot.front();
    assert(first.lastUse == sTextureUse && extended->refs == 0);
    s_SIM_GXVRamTex = GX_VRAM_TEX_0_A;
    s_texImageParam.textureOffset = 32;
    // Identical zero-filled data from a mapped bank must hit the same cache entry.
    assert(G3SIM_AcquireTexture() == extended);
    SIM::G3::InspectTextures(snapshot);
    assert(snapshot.size() == 1 && snapshot[0].serial == first.serial && snapshot[0].lastUse > first.lastUse);
    glDrawArrays = [](GLenum mode, GLint, GLsizei count) { assert(mode == GL_TRIANGLES && count == 6); };
    DrawTriangles(4, 6);
    DrawTriangles(10, 6);
    const auto stats = SIM::G3::FinishFrame();
    assert(stats.draws == 2 && stats.triangles == 4 && stats.hits == 1 && stats.uploads == 1);
    assert(stats.textures == 1 && stats.gpuBytes == 256 && stats.uploadedBytes == 256 && stats.sourceBytes == 128);
    const auto idle = SIM::G3::FinishFrame();
    assert(!idle.draws && !idle.triangles && !idle.hits && !idle.uploads && !idle.uploadedBytes);
    assert(idle.textures == stats.textures && idle.gpuBytes == stats.gpuBytes && idle.sourceBytes == stats.sourceBytes);
    sGPUTextures.clear();
    delete extended;
    SIM::G3::InspectTextures(snapshot);
    assert(snapshot.empty());
    // The test GL driver reuses the same name after eviction.
    G3Texture *reloaded = G3SIM_AcquireTexture();
    SIM::G3::InspectTextures(snapshot);
    assert(snapshot.size() == 1 && snapshot[0].id == first.id && snapshot[0].serial != first.serial);
    sGPUTextures.clear();
    delete reloaded;
}

int main()
{
    TestWireless();
    TestMatrices();
    TestFog();
    TestTextureBanks();
    puts("PASS: native WVR completion, matrix modes and readback, fog color, texture banks, extended storage and graphics statistics");
}
