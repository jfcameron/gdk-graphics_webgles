// © Joseph Cameron - MIT License

#include "conformance.h"
#include "test_include.h"

#include <gdk/graphics/model_data.h>
#include <gdk/graphics/webgl1es2_context.h>
#include <gdk/graphics/webgl1es2_profile.h>

#include <cstddef>
#include <string_view>
#include <utility>

namespace {
    using gdk::graphics::conformance::read_texel;

    constexpr std::string_view FILLS_THE_VIEW = R"V0G0N(
        attribute highp vec3 a_Position;

        void main() { gl_Position = vec4(a_Position.xy * 4.0 - 2.0, 0.0, 1.0); }
    )V0G0N";

    //! the texel's red, green and blue, or with _Alpha its alpha in all three, as the window may keep no alpha
    constexpr std::string_view READS_A_TEXEL = R"V0G0N(
        uniform sampler2D _Texture;
        uniform mediump vec2 _At;
        uniform mediump float _Alpha;

        void main() {
            lowp vec4 texel = texture2D(_Texture, _At);
            gl_FragColor = vec4(_Alpha > 0.5 ? texel.aaa : texel.rgb, 1.0);
        }
    )V0G0N";

    constexpr std::string_view READS_A_VOXEL = R"V0G0N(
        uniform sampler2D _Volume;
        uniform mediump float _Volume_Size;
        uniform mediump vec3 _Volume_Wrap;
        uniform mediump float _Volume_Smooth;
        uniform mediump vec3 _At;
        uniform mediump float _Alpha;

        void main() {
            lowp vec4 texel = gdk_volume(_Volume, _Volume_Size, _Volume_Wrap, _Volume_Smooth, _At);
            gl_FragColor = vec4(_Alpha > 0.5 ? texel.aaa : texel.rgb, 1.0);
        }
    )V0G0N";

    //! draws the unit quad over the window's bottom left pixel, reading back what the shader made of a texel there
    struct reader final {
        gdk::graphics::webgl1es2_context &context;
        gdk::graphics::material_ptr_type pMaterial;
        gdk::graphics::scene_ptr_type pScene;
        gdk::graphics::screen_camera_ptr_type pCamera;
        gdk::graphics::entity_ptr_type pEntity;

        reader(gdk::graphics::context &aContext, const std::string_view aFragmentSource)
        : context(dynamic_cast<gdk::graphics::webgl1es2_context &>(aContext))
        , pMaterial(context.make_material(context.make_shader(FILLS_THE_VIEW, aFragmentSource),
            gdk::graphics::material::render_mode::opaque, gdk::graphics::material::face_culling_mode::none))
        , pScene(context.make_scene())
        , pCamera(context.make_camera())
        , pEntity(context.make_entity(context.make_model(gdk::graphics::model::usage_hint::upload_once,
            gdk::graphics::model_data::make_quad()), pMaterial)) {
            pCamera->set_orthographic_projection({1, 1}, 0.01f, 10, 1);
            pCamera->set_transform({0.5f, 0.5f, 1}, gdk::graphics::quaternion_type::identity);

            pScene->add(pCamera);
            pScene->add(pEntity);
        }

        [[nodiscard]] read_texel read() {
            read_texel out{};

            for (const auto alpha : {false, true}) {
                pMaterial->set_float("_Alpha", alpha ? 1.0f : 0.0f);
                pScene->draw({1, 1});

                const auto pixel = context.read_pixels(0, 0, 1, 1);

                if (alpha) out[3] = std::to_integer<int>(pixel[0]);
                else for (std::size_t i = 0; i < 3; ++i)
                    out[i] = std::to_integer<int>(pixel[i]);
            }

            return out;
        }
    };

    [[nodiscard]] float middle_of(const std::size_t aTexel, const std::size_t aCount) {
        return (static_cast<float>(aTexel) + 0.5f) / static_cast<float>(aCount);
    }
}

namespace gdk::graphics::conformance {
    context_ptr_type make_context(std::optional<profile> aProfile) {
        initGL();

        return webgl1es2_context::make(std::move(aProfile));
    }

    std::string_view implementation() { return "webgles"; }

    profile minimum_profile() { return webgl1_minimum(); }

    bool checks_shaders() { return true; }

    std::optional<std::vector<read_texel>> read_texels(context &aContext, const texture_ptr_type &aTexture,
        const std::size_t aWidth, const std::size_t aHeight) {
        reader subject(aContext, READS_A_TEXEL);

        subject.pMaterial->set_texture("_Texture", aTexture);

        std::vector<read_texel> out;

        for (std::size_t y = 0; y < aHeight; ++y)
            for (std::size_t x = 0; x < aWidth; ++x) {
                subject.pMaterial->set_vector2("_At", {middle_of(x, aWidth), middle_of(y, aHeight)});

                out.push_back(subject.read());
            }

        return out;
    }

    std::optional<std::vector<read_texel>> read_volume_texels(context &aContext,
        const volume_texture_ptr_type &aVolume, const std::size_t aWidth, const std::size_t aHeight,
        const std::size_t aDepth) {
        reader subject(aContext, READS_A_VOXEL);

        subject.pMaterial->set_volume_texture("_Volume", aVolume);

        std::vector<read_texel> out;

        for (std::size_t z = 0; z < aDepth; ++z)
            for (std::size_t y = 0; y < aHeight; ++y)
                for (std::size_t x = 0; x < aWidth; ++x) {
                    subject.pMaterial->set_vector3("_At",
                        {middle_of(x, aWidth), middle_of(y, aHeight), middle_of(z, aDepth)});

                    out.push_back(subject.read());
                }

        return out;
    }
}
