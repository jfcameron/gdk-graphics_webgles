// © Joseph Cameron - MIT License

#include <jfc/catch.hpp>

#include "test_include.h"

#include <gdk/graphics/ext/wide_view.h>
#include <gdk/graphics/webgl1es2_context.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

using namespace gdk::graphics;

namespace {
    using rgba = std::array<unsigned char, 4>;

    constexpr rgba RED{0xFF, 0, 0, 0xFF};
    constexpr rgba GREEN{0, 0xFF, 0, 0xFF};
    constexpr rgba BLUE{0, 0, 0xFF, 0xFF};
    constexpr rgba YELLOW{0xFF, 0xFF, 0, 0xFF};
    constexpr rgba BLACK{0, 0, 0, 0xFF};

    [[nodiscard]] rgba pixel_at(const int aX, const int aY) {
        rgba out{};

        glReadPixels(aX, aY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, out.data());

        return out;
    }

    [[nodiscard]] material_ptr_type solid(webgl1es2_context &aContext, const rgba &aColor) {
        const std::vector<texture_data::channel_type> texel(aColor.begin(), aColor.end());

        auto pMaterial = aContext.make_material(aContext.make_alpha_cutoff_shader());

        pMaterial->set_texture("_Texture", aContext.make_texture({.width = 1, .height = 1,
            .format = texture::format::rgba, .data = texel.data()}));
        pMaterial->set_vector2("_UVScale", {1, 1});

        return pMaterial;
    }

    [[nodiscard]] vector3_type at_angles(const float aAzimuthDegrees, const float aElevationDegrees) {
        const auto azimuth = aAzimuthDegrees * 3.14159265f / 180, elevation = aElevationDegrees * 3.14159265f / 180;

        return {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), -std::cos(azimuth) * std::cos(elevation)};
    }
}

TEST_CASE("a wide view shows each thing where its projection places it", "[webgles][wide_view]") {
    initGL();

    constexpr int PICTURE = 128;

    const auto pContext = webgl1es2_context::make();
    const auto pWorld = pContext->make_scene();
    const auto pSphere = pContext->make_sphere_model();

    struct marker final {
        vector3_type direction;
        rgba colour;
    };

    const std::array<marker, 4> markers{{
        {at_angles(-60, 0), RED},
        {at_angles(30, 35), GREEN},
        {at_angles(95, -10), BLUE},
        {at_angles(-20, -25), YELLOW},
    }};

    std::vector<entity_ptr_type> held;

    for (const auto &m : markers) {
        const auto &pMarker = held.emplace_back(pContext->make_entity(pSphere, solid(*pContext, m.colour)));

        pMarker->set_transform(m.direction * 10, quaternion_type::identity, {3, 3, 3});
        pWorld->add(pMarker);
    }

    const auto shows_each = [&](const ext::wide_projection &aProjection, const std::size_t aShown) {
        ext::wide_view view(pContext, pWorld, aProjection, 0.1f, 100, {PICTURE, PICTURE}, {});

        pWorld->draw({PICTURE, PICTURE});
        view.draw({PICTURE, PICTURE});

        std::size_t shown = 0;

        for (const auto &m : markers) {
            const auto at = aProjection.picture_point_of(m.direction);

            if (!at || std::abs(at->x) > 0.9f || std::abs(at->y) > 0.9f) continue;

            ++shown;

            const auto x = static_cast<int>((at->x + 1) / 2 * PICTURE), y = static_cast<int>((at->y + 1) / 2 * PICTURE);

            INFO(x << ", " << y);
            CHECK(pixel_at(x, y) == m.colour);
        }

        CHECK(shown == aShown);
        CHECK(pixel_at(PICTURE / 2, PICTURE / 2) == BLACK);
    };

    SECTION("through one texture camera") {
        shows_each(ext::wide_projection(ext::wide_projection::kind::panini, 100 * 3.14159265f / 180, 1, {}), 2);
    }

    SECTION("through the cube's faces") {
        shows_each(ext::wide_projection(ext::wide_projection::kind::panini, 220 * 3.14159265f / 180, 1, {}), 4);
    }
}
