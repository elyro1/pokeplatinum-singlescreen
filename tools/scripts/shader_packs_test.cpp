#include <SDL2/SDL.h>
#include <simulator/glad/glad.h>
#include <simulator/sim_shader_packs.hpp>

#include <array>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using namespace SIM::ShaderPacks;

static void Write(const fs::path &path, const std::string &text)
{
    std::ofstream file(path);
    file << text;
    file.close();
    assert(file);
}

static void Fallback(const Programs &programs, const char *reason)
{
    assert(!programs.material && !programs.world && !programs.screen);
    assert(Error().find(reason) != std::string::npos);
    assert(glGetError() == GL_NO_ERROR);
}

using Pixel = std::array<unsigned char, 4>;

static Pixel Sample(int x, int y)
{
    Pixel pixel;
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    return pixel;
}

int main()
{
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto *window = SDL_CreateWindow("Shader packs", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    assert(window);
    auto context = SDL_GL_CreateContext(window);
    assert(context && gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress));
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    assert(Discover().empty());
    Fallback(Update("Absent", false, false), "folder");
    Fallback(Update("../escape", false, true), "Invalid");
    std::string example, second;
    assert(CreateExample(example));
    assert(CreateExample(second) && second != example);
    fs::create_directory("shaderpacks/.hidden");
    fs::create_directory_symlink(example, "shaderpacks/linked");
    assert(Discover() == std::vector<std::string>({example, second}));
    auto initial = Update(example.c_str(), false, true);
    assert(initial.world && initial.material && !initial.screen && Error().empty());
    auto full = Update(example.c_str(), true, false);
    assert(!full.world && full.material && full.screen && Error().empty());
    assert(!glIsProgram(initial.world) && initial.material == full.material);

    fs::path folder = fs::path("shaderpacks") / example;
    auto post = folder / "post.glsl", material = folder / "material.glsl";
    Write(post, "broken");
    assert(Update(example.c_str(), true, false).screen == full.screen);
    RequestReload();
    Fallback(Update(example.c_str(), true, false), "post.glsl");
    assert(!glIsProgram(full.screen) && !glIsProgram(full.material));
    Write(post, "vec3 packPost(vec3 rgb, vec2 uv, vec2 texel) { return packSample(uv + texel).bgr; }");
    fs::remove(material);
    SDL_Delay(520);
    auto fixed = Update(example.c_str(), true, true);
    assert(fixed.screen && !fixed.material && Error().empty());

    // A real framebuffer copy and neighbor read, including a nonzero viewport origin.
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(2, 3, 42, 37);
    glActiveTexture(GL_TEXTURE3);
    DrawScreen();
    GLint value;
    glGetIntegerv(GL_CURRENT_PROGRAM, &value);
    assert(value == 0);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &value);
    assert(value == GL_TEXTURE3);
    assert(Sample(0, 0)[0] == 255 && Sample(2, 3)[2] == 255 && Sample(43, 39)[2] == 255);
    glViewport(0, 0, 64, 64);
    DrawScreen();
    assert(Sample(0, 0)[2] == 255 && Sample(2, 3)[0] == 255);
    assert(glGetError() == GL_NO_ERROR);

    SDL_Delay(520);
    assert(Update(example.c_str(), true, true).screen == fixed.screen);
    auto world = Update(example.c_str(), false, true);
    assert(world.world && !world.material && !world.screen);
    // Correct GLSL, wrong entry point. The fragment must fail to link.
    Write(post, "vec3 other(vec3 rgb) { return rgb; }");
    SDL_Delay(520);
    Fallback(Update(example.c_str(), false, true), "post.glsl");
    assert(!glIsProgram(world.world));
    fs::remove(post);
    Write(material, "void main() {}");
    RequestReload();
    Fallback(Update(example.c_str(), false, true), "material.glsl");
    Write(material, std::string(65537, ' '));
    RequestReload();
    Fallback(Update(example.c_str(), false, true), "65536");
    fs::remove(material);
    fs::create_symlink("../" + second + "/material.glsl", material);
    RequestReload();
    Fallback(Update(example.c_str(), false, true), "material.glsl");
    fs::remove(material);
    fs::copy_file(fs::path("shaderpacks") / second / "material.glsl", material);
    RequestReload();
    auto only = Update(example.c_str(), false, false);
    assert(only.material && !only.world && !only.screen);
    fs::remove(material);
    RequestReload();
    Fallback(Update(example.c_str(), false, false), "Expected");
    assert(!glIsProgram(only.material));
    Update("", false, true);
    assert(Error().empty());
    Destroy();
    glDeleteVertexArrays(1, &vao);
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::cout << "Shader pack tests passed\n";
}
