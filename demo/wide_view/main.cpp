// © Joseph Cameron - MIT License

#include <gdk/graphics/ext/wide_view.h>
#include <gdk/graphics/webgl1es2_context.h>
#include <gdk/timing/game_loop.h>
#include <gdk/windowing/glfw_window.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace gdk;
using namespace gdk::graphics;
using namespace gdk::timing;

namespace {
    using kind = ext::wide_projection::kind;

    constexpr float PI = 3.14159265f;
    constexpr float NEAR = 0.05f;
    constexpr float FAR = 200;

    struct choice final {
        const char *name;
        kind of;
        float degrees;
    };

    constexpr std::array<choice, 9> CHOICES{{
        {"rectilinear", kind::rectilinear, 90},
        {"rectilinear", kind::rectilinear, 150},
        {"panini", kind::panini, 150},
        {"stereographic", kind::stereographic, 150},
        {"equidistant", kind::equidistant, 150},
        {"panini", kind::panini, 170},
        {"stereographic", kind::stereographic, 220},
        {"equidistant", kind::equidistant, 300},
        {"equidistant", kind::equidistant, 360},
    }};

    [[nodiscard]] material_ptr_type painted(webgl1es2_context &aContext,
        const std::vector<texture_data::channel_type> &aTexels, const int aWidth, const vector2_type &aRepeats) {
        auto pMaterial = aContext.make_material(aContext.make_alpha_cutoff_shader());

        pMaterial->set_texture("_Texture", aContext.make_texture({.width = static_cast<std::size_t>(aWidth),
            .height = aTexels.size() / 4 / static_cast<std::size_t>(aWidth), .format = texture::format::rgba,
            .data = aTexels.data()}));
        pMaterial->set_vector2("_UVScale", aRepeats);
        pMaterial->set_vector2("_UVOffset", {0, 0});

        return pMaterial;
    }

    [[nodiscard]] std::vector<texture_data::channel_type> hue(const float aTurn) {
        const auto channel = [aTurn](const float aOffset) {
            return static_cast<texture_data::channel_type>(127.5f + 127.5f * std::cos(2 * PI * (aTurn + aOffset)));
        };

        return {channel(0), channel(2.f / 3), channel(1.f / 3), 0xFF};
    }

    [[nodiscard]] ext::wide_projection projection_of(const choice &aChoice, const float aDegrees,
        const float aAspectRatio) {
        return ext::wide_projection(aChoice.of, aDegrees * PI / 180, aAspectRatio, {});
    }
}

int main() {
    const auto pWindow = windowing::glfw_window::make("wide view");
    auto *const pGLFW = pWindow->ptr_to_implementation().get();

    const auto pContext = webgl1es2_context::make();
    const auto pWorld = pContext->make_scene();

    std::vector<entity_ptr_type> things;

    const auto add = [&](const model_ptr_type &apModel, const material_ptr_type &apMaterial,
        const vector3_type &aPosition, const quaternion_type &aRotation, const vector3_type &aScale) {
        auto &pThing = things.emplace_back(pContext->make_entity(apModel, apMaterial));

        pThing->set_transform(aPosition, aRotation, aScale);
        pWorld->add(pThing);
    };

    const auto pQuad = pContext->make_model(model::usage_hint::upload_once, model_data::make_quad());
    const auto pCube = pContext->make_cube_model();

    add(pQuad, painted(*pContext, {0x30, 0x30, 0x30, 0xFF, 0x90, 0x90, 0x90, 0xFF,
        0x90, 0x90, 0x90, 0xFF, 0x30, 0x30, 0x30, 0xFF}, 2, {100, 100}),
        {-100, -1.5f, 100}, quaternion_type::from_angle_axis(-PI / 2, {1, 0, 0}), {200, 200, 1});

    constexpr int PILLARS = 24;

    for (int i = 0; i < PILLARS; ++i) {
        const auto turn = static_cast<float>(i) / PILLARS;
        const auto azimuth = 2 * PI * turn;

        add(pCube, painted(*pContext, hue(turn), 1, {1, 1}),
            {12 * std::sin(azimuth), 2.5f, -12 * std::cos(azimuth)}, {}, {1, 8, 1});
    }

    const auto pRail = painted(*pContext, {0xFF, 0xFF, 0xFF, 0xFF}, 1, {1, 1});

    add(pCube, pRail, {0, 0.5f, -6}, {}, {80, 0.15f, 0.15f});
    add(pCube, pRail, {0, 4, -6}, {}, {80, 0.15f, 0.15f});
    add(pCube, pRail, {-4, 0.5f, 0}, {}, {0.15f, 0.15f, 80});
    add(pCube, pRail, {4, 0.5f, 0}, {}, {0.15f, 0.15f, 80});

    auto [width, height] = pWindow->window_size();
    std::size_t chosen = 2;
    float degrees = CHOICES[chosen].degrees;
    float heading = 0;
    bool spaceWasHeld = false;

    ext::wide_view view(pContext, pWorld, projection_of(CHOICES[chosen], degrees, static_cast<float>(width) / height),
        NEAR, FAR, {width, height}, {});
    view.set_clear_color(color::cornflower_blue);

    const auto show = [&] {
        const auto title = std::string(CHOICES[chosen].name) + " " + std::to_string(static_cast<int>(degrees))
            + "°  (space: next, left/right: turn, up/down: zoom)";

        glfwSetWindowTitle(pGLFW, title.c_str());
    };

    show();

    game_loop(frames_per_second{60}, [&](const game_loop::frame aFrame) {
        const auto delta = static_cast<float>(aFrame.delta);

        windowing::glfw_window::poll_events();

        const auto held = [pGLFW](const int aKey) { return glfwGetKey(pGLFW, aKey) == GLFW_PRESS; };

        const auto [newWidth, newHeight] = pWindow->window_size();
        const auto resized = newWidth != width || newHeight != height;
        width = newWidth;
        height = newHeight;

        auto reproject = resized;

        const auto spaceHeld = held(GLFW_KEY_SPACE);

        if (spaceHeld && !spaceWasHeld) {
            chosen = (chosen + 1) % CHOICES.size();
            degrees = CHOICES[chosen].degrees;
            reproject = true;
        }

        spaceWasHeld = spaceHeld;

        const auto zoom = (held(GLFW_KEY_DOWN) ? 1.f : 0.f) - (held(GLFW_KEY_UP) ? 1.f : 0.f);

        if (zoom != 0) {
            const auto of = CHOICES[chosen].of;
            const auto widest = of == kind::rectilinear ? 179.f : of == kind::equidistant ? 360.f : 359.f;

            degrees = std::clamp(degrees + zoom * 60 * delta, 5.f, widest);
            reproject = true;
        }

        if (reproject && width > 0 && height > 0) {
            view.set_projection(projection_of(CHOICES[chosen], degrees, static_cast<float>(width) / height), NEAR, FAR);

            if (resized) view.set_picture_size({width, height});

            show();
        }

        heading += ((held(GLFW_KEY_LEFT) ? 1.f : 0.f) - (held(GLFW_KEY_RIGHT) ? 1.f : 0.f)) * delta;

        view.set_transform({0, 0, 0}, quaternion_type::from_angle_axis(heading, {0, 1, 0}));

        pWorld->draw({width, height});
        view.draw({width, height});

        pWindow->swap_buffers();

        return pWindow->should_close();
    }).run();

    return EXIT_SUCCESS;
}
