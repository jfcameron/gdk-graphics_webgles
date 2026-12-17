// © Joseph Cameron - MIT License

#include <gdk/math/constants.h>
#include <gdk/graphics/webgl1es2_gl_state.h>
#include <jfc/catch.hpp>
#include <jfc/types.h>

#include "test_include.h"

#include <gdk/graphics/exception.h>
#include <gdk/graphics/types.h>
#include <gdk/graphics/webgl1es2_context.h>
#include <gdk/graphics/webgl1es2_entity.h>
#include <gdk/graphics/webgl1es2_material.h>
#include <gdk/graphics/webgl1es2_model.h>
#include <gdk/graphics/webgl1es2_scene.h>
#include <gdk/graphics/webgl1es2_screen_camera.h>
#include <gdk/graphics/webgl1es2_shader_program.h>
#include <gdk/graphics/webgl1es2_texture_camera.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

using namespace gdk;

namespace {
    [[nodiscard]] std::shared_ptr<gdk::graphics::gl_state> test_gl_state_ptr() {
        static auto pState = std::make_shared<gdk::graphics::gl_state>();

        return pState;
    }

    [[nodiscard]] gdk::graphics::gl_state &test_gl_state() { return *test_gl_state_ptr(); }
}
using namespace gdk::graphics;

namespace {
    constexpr float SENTINEL = 999.0f;

    const intvector2_type FRAME_BUFFER_SIZE(400, 300);

    [[nodiscard]] std::shared_ptr<webgl1es2_material> a_material(
        const material::render_mode aRenderMode = material::render_mode::opaque) {
        return std::make_shared<webgl1es2_material>(
            webgl1es2_shader_program::make_alpha_cutoff(),
            material::face_culling_mode::none,
            aRenderMode);
    }

    [[nodiscard]] std::shared_ptr<webgl1es2_entity> an_entity(
        const std::shared_ptr<webgl1es2_material> &aMaterial,
        const vector3_type &aPosition = vector3_type::zero) {
        auto pEntity = std::make_shared<webgl1es2_entity>(
            webgl1es2_model::make_cube(), aMaterial);

        pEntity->set_transform(aPosition, quaternion_type::identity);

        return pEntity;
    }

    [[nodiscard]] std::shared_ptr<webgl1es2_screen_camera> a_camera() {
        auto pCamera = std::make_shared<webgl1es2_screen_camera>();
        pCamera->set_perspective_projection(1.0f, 0.1f, 100.0f, 1.0f);
        pCamera->set_transform(vector3_type::zero, quaternion_type::identity);

        return pCamera;
    }

    [[nodiscard]] GLuint current_program() {
        GLint handle = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &handle);

        return static_cast<GLuint>(handle);
    }

    [[nodiscard]] std::vector<GLfloat> read_mvp() {
        std::vector<GLfloat> out(16, -1.0f);
        glGetUniformfv(current_program(), glGetUniformLocation(current_program(), "_MVP"),
            &out.front());

        return out;
    }

    void mark(webgl1es2_material &aMaterial) {
        aMaterial.activate(test_gl_state());

        auto marker = matrix4x4_type::identity;
        marker.set(3, 0, SENTINEL);

        aMaterial.getShaderProgram()->try_set_uniform("_MVP", marker);
    }

    [[nodiscard]] bool nothing_was_drawn() {
        return read_mvp().at(12) == SENTINEL;
    }

    [[nodiscard]] std::vector<GLfloat> expected_mvp(const webgl1es2_screen_camera &aCamera,
        const webgl1es2_entity &aEntity) {
        const auto product = aCamera.get_projection_matrix() * aCamera.get_view_matrix()
            * aEntity.getModelMatrix();

        std::vector<GLfloat> out;
        for (std::size_t column = 0; column < matrix4x4_type::order; ++column)
            for (std::size_t row = 0; row < matrix4x4_type::order; ++row)
                out.push_back(product.get(column, row));

        return out;
    }

    void require_matches(const std::vector<GLfloat> &aUploaded, const std::vector<GLfloat> &aExpected) {
        REQUIRE(aUploaded.size() == aExpected.size());

        for (std::size_t k = 0; k < aExpected.size(); ++k)
            REQUIRE(aUploaded.at(k) == Approx(aExpected.at(k)).margin(1e-4f));
    }
}

TEST_CASE("gdk::webgl1es2_scene camera membership", "[gdk::webgl1es2_scene]")
{
    initGL();

    webgl1es2_scene scene(test_gl_state_ptr());

    const auto pMaterial = a_material();
    const auto pEntity = an_entity(pMaterial, {0, 0, -10});
    const auto pCamera = a_camera();

    scene.add(pEntity);

    SECTION("a scene with no camera draws nothing")
    {
        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("an added camera draws the scene's entities through itself")
    {
        scene.add(pCamera);

        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pEntity));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("a removed camera stops drawing")
    {
        scene.add(pCamera);
        scene.remove(pCamera);

        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("removing a camera that was never added is harmless")
    {
        scene.add(pCamera);
        scene.remove(a_camera());   

        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pEntity));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("adding the same camera twice draws through it once")
    {
        scene.add(pCamera);
        scene.add(pCamera);

        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pEntity));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("a texture camera is accepted on its own overload and draws")
    {
        auto pTextureCamera = std::make_shared<webgl1es2_texture_camera>();
        pTextureCamera->set_perspective_projection(1.0f, 0.1f, 100.0f, 1.0f);
        pTextureCamera->set_transform(vector3_type::zero,
            quaternion_type::identity);

        scene.add(pTextureCamera);

        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE_FALSE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("a null camera is ignored rather than stored")
    {
        REQUIRE_NOTHROW(scene.add(std::shared_ptr<const screen_camera>()));
        REQUIRE_NOTHROW(scene.remove(std::shared_ptr<const screen_camera>()));
        REQUIRE_NOTHROW(scene.add(std::shared_ptr<const texture_camera>()));
        REQUIRE_NOTHROW(scene.remove(std::shared_ptr<const texture_camera>()));

        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }
}

TEST_CASE("additive groups report material activations and reset their counts between passes", "[gdk::webgl1es2_scene]") {
    initGL();
    const auto pState=std::make_shared<gl_state>();
    webgl1es2_scene scene(pState);
    const auto pMaterial=a_material(material::render_mode::additive);
    const auto pCamera=a_camera();
    std::vector<std::shared_ptr<webgl1es2_entity>> entities;
    for (int at=0; at<12; ++at) {
        entities.push_back(an_entity(pMaterial,{0,0,-5.0f-static_cast<float>(at)}));
        scene.add(entities.back());
    }
    scene.add(pCamera);
    scene.draw(FRAME_BUFFER_SIZE);
    const auto first=pState->taken();
    REQUIRE(first.draws==12); REQUIRE(first.materials==1);
    pMaterial->set_vector4("_Color",vector4_type{0.25f,0.5f,0.75f,1});
    scene.draw(FRAME_BUFFER_SIZE);
    const auto next=pState->taken();
    REQUIRE(next.draws==12); REQUIRE(next.materials==1);
    GLfloat color[4]{};
    const auto shader=pMaterial->getShaderProgram();
    glGetUniformfv(shader->handle(),glGetUniformLocation(shader->handle(),"_Color"),color);
    REQUIRE(color[0]==Approx(0.25f)); REQUIRE(color[2]==Approx(0.75f));
}

TEST_CASE("gdk::webgl1es2_scene entity membership", "[gdk::webgl1es2_scene]")
{
    initGL();

    webgl1es2_scene scene(test_gl_state_ptr());

    const auto pMaterial = a_material();
    const auto pCamera = a_camera();

    scene.add(pCamera);

    SECTION("a scene with no entities draws nothing")
    {
        mark(*pMaterial);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("removing an entity takes it out")
    {
        const auto pEntity = an_entity(pMaterial, {0, 0, -10});
        scene.add(pEntity);

        scene.remove(pEntity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
    }

    SECTION("**removing one entity leaves the others of its material and model drawn**, and taking out one the scene "
        "never held, or one twice, takes out nothing else")
    {
        const auto pModel = webgl1es2_model::make_cube();
        const auto pOtherMaterial = a_material();

        std::vector<std::shared_ptr<webgl1es2_entity>> entities;

        for (int each = 0; each < 3; ++each) {
            entities.push_back(std::make_shared<webgl1es2_entity>(pModel, pMaterial));
            entities.back()->set_transform({static_cast<float>(each) - 1.0f, 0, -10}, quaternion_type::identity);
            scene.add(entities.back());
        }

        const auto pApart = an_entity(pOtherMaterial, {0, 1, -10});
        scene.add(pApart);

        const auto pNever = std::make_shared<webgl1es2_entity>(pModel, pMaterial);

        static_cast<void>(test_gl_state().taken());
        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(test_gl_state().taken().draws == 4);

        scene.remove(entities[1]);
        scene.remove(pNever);
        scene.remove(entities[1]);

        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(test_gl_state().taken().draws == 3);

        scene.remove(entities[0]);
        scene.remove(entities[2]);

        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(test_gl_state().taken().draws == 1);

        scene.remove(pApart);

        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(test_gl_state().taken().draws == 0);

        scene.add(entities[1]);

        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(test_gl_state().taken().draws == 1);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("and letting go of an entity takes it out on its own")
    {
        {
            const auto pEntity = an_entity(pMaterial, {0, 0, -10});
            scene.add(pEntity);

            mark(*pMaterial);
            scene.draw(FRAME_BUFFER_SIZE);

            REQUIRE_FALSE(nothing_was_drawn());
        }

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
    }

    SECTION("one entity can be in two scenes, and leaves both when it is dropped")
    {
        webgl1es2_scene other(test_gl_state_ptr());

        const auto pOtherCamera = a_camera();

        other.add(pOtherCamera);

        {
            const auto pEntity = an_entity(pMaterial, {0, 0, -10});

            scene.add(pEntity);
            other.add(pEntity);

            mark(*pMaterial);
            scene.draw(FRAME_BUFFER_SIZE);
            REQUIRE_FALSE(nothing_was_drawn());

            mark(*pMaterial);
            other.draw(FRAME_BUFFER_SIZE);
            REQUIRE_FALSE(nothing_was_drawn());
        }

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(nothing_was_drawn());

        mark(*pMaterial);
        other.draw(FRAME_BUFFER_SIZE);
        REQUIRE(nothing_was_drawn());
    }

    SECTION("a hidden entity in the scene draws nothing")
    {
        auto pEntity = an_entity(pMaterial, {0, 0, -10});
        scene.add(pEntity);

        pEntity->hide();

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());

        pEntity->show();

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE_FALSE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("a null entity is ignored rather than stored")
    {
        REQUIRE_NOTHROW(scene.add(std::shared_ptr<const entity>()));

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("opaque and transparent entities are both drawn")
    {
        const auto pOpaqueMaterial = a_material(material::render_mode::opaque);
        const auto pTransparentMaterial = a_material(material::render_mode::transparent);

        const auto pOpaque = an_entity(pOpaqueMaterial, {-2, 0, -10});
        const auto pTransparent = an_entity(pTransparentMaterial, {2, 0, -10});

        SECTION("the opaque one alone")
        {
            scene.add(pOpaque);

            mark(*pOpaqueMaterial);
            scene.draw(FRAME_BUFFER_SIZE);

            require_matches(read_mvp(), expected_mvp(*pCamera, *pOpaque));
        }

        SECTION("the transparent one alone")
        {
            scene.add(pTransparent);

            mark(*pTransparentMaterial);
            scene.draw(FRAME_BUFFER_SIZE);

            require_matches(read_mvp(), expected_mvp(*pCamera, *pTransparent));
        }

        REQUIRE(!webgles_test::glGetError());
    }
}

TEST_CASE("gdk::webgl1es2_scene draw order", "[gdk::webgl1es2_scene]")
{
    initGL();

    webgl1es2_scene scene(test_gl_state_ptr());

    const auto pCamera = a_camera();   
    scene.add(pCamera);

    const auto pMaterial = a_material(material::render_mode::transparent);

    SECTION("transparent entities are drawn back to front")
    {
        const auto pNear = an_entity(pMaterial, {0, 0, -5});
        const auto pFar = an_entity(pMaterial, {0, 0, -30});

        scene.add(pFar);
        scene.add(pNear);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pNear));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("under an orthographic camera, back to front is along the view, not distance across it")
    {
        pCamera->set_orthographic_projection({2000, 2000}, 0.1f, 100.0f, 1.0f);

        const auto pNearAcross = an_entity(pMaterial, {500, 0, -5});
        const auto pFarAhead = an_entity(pMaterial, {0, 0, -6});

        scene.add(pNearAcross);
        scene.add(pFarAhead);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pNearAcross));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("opaque entities are drawn before transparent ones")
    {
        const auto pOpaqueMaterial = a_material(material::render_mode::opaque);

        const auto pOpaque = an_entity(pOpaqueMaterial, {0, 0, -5});
        const auto pTransparent = an_entity(pMaterial, {0, 0, -30});

        scene.add(pOpaque);
        scene.add(pTransparent);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pTransparent));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("the order follows the camera, not the order they were added")
    {
        const auto pA = an_entity(pMaterial, {0, 0, -5});
        const auto pB = an_entity(pMaterial, {0, 0, -30});

        scene.add(pA);
        scene.add(pB);

        scene.draw(FRAME_BUFFER_SIZE);
        require_matches(read_mvp(), expected_mvp(*pCamera, *pA));

        pCamera->set_transform({0, 0, -50},
            quaternion_type::from_euler(vector3_type{0, gdk::math::numbers::pi_v<float>, 0}));

        scene.draw(FRAME_BUFFER_SIZE);
        require_matches(read_mvp(), expected_mvp(*pCamera, *pB));

        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("what is added is drawn last, after what is transparent, even nearer")
    {
        const auto pAdded = an_entity(a_material(material::render_mode::additive), {0, 0, -5});
        const auto pTransparent = an_entity(pMaterial, {0, 0, -30});

        scene.add(pAdded);
        scene.add(pTransparent);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pAdded));
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("depth writing is on again after a frame that ended on something added, so the next clear clears it")
    {
        const auto pAdded = an_entity(a_material(material::render_mode::additive), {0, 0, -5});

        scene.add(pAdded);

        scene.draw(FRAME_BUFFER_SIZE);

        require_matches(read_mvp(), expected_mvp(*pCamera, *pAdded));

        GLboolean writing = GL_FALSE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &writing);

        REQUIRE(writing == GL_TRUE);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("something added can be taken out again")
    {
        const auto pAddedMaterial = a_material(material::render_mode::additive);
        const auto pAdded = an_entity(pAddedMaterial, {0, 0, -5});

        scene.add(pAdded);
        scene.remove(pAdded);

        mark(*pAddedMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
        REQUIRE(!webgles_test::glGetError());
    }
}

TEST_CASE("entities outside the view volume are not drawn", "[gdk::webgl1es2_scene][culling]")
{
    initGL();

    webgl1es2_scene scene(test_gl_state_ptr());

    const auto pMaterial = a_material();
    const auto pCamera = a_camera();

    scene.add(pCamera);

    SECTION("something in front of the camera still draws")
    {
        const auto pEntity = an_entity(pMaterial, {0, 0, -10});
        scene.add(pEntity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE_FALSE(nothing_was_drawn());
    }

    SECTION("something behind the camera does not")
    {
        const auto pEntity = an_entity(pMaterial, {0, 0, 50});
        scene.add(pEntity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
    }

    SECTION("nor does something far off to the side")
    {
        const auto pEntity = an_entity(pMaterial, {5000, 0, -10});
        scene.add(pEntity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(nothing_was_drawn());
    }

    SECTION("and moving it back into view draws it again")
    {
        const auto pEntity = an_entity(pMaterial, {0, 0, 50});
        scene.add(pEntity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE(nothing_was_drawn());

        pEntity->set_transform({0, 0, -10}, quaternion_type::identity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);
        REQUIRE_FALSE(nothing_was_drawn());
    }

    SECTION("an entity straddling the edge is kept, not dropped")
    {
        const auto pEntity = an_entity(pMaterial, {0, 0, 0});
        scene.add(pEntity);

        mark(*pMaterial);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE_FALSE(nothing_was_drawn());
    }
}

TEST_CASE("an entity is drawn even when it lands where a dead one was",
    "[gdk::webgl1es2_scene]")
{
    initGL();

    alignas(webgl1es2_entity) static std::byte storage[sizeof(webgl1es2_entity)];

    webgl1es2_scene scene(test_gl_state_ptr());

    const auto pMaterial = a_material();

    const auto pCamera = a_camera();

    scene.add(pCamera);

    const auto entity_in_storage = [&pMaterial] {
        auto *const pRaw = new (storage) webgl1es2_entity(webgl1es2_model::make_cube(), pMaterial);

        pRaw->set_transform({0, 0, -10}, quaternion_type::identity);

        return std::shared_ptr<webgl1es2_entity>(pRaw,
            [](webgl1es2_entity *apDoomed) { apDoomed->~webgl1es2_entity(); });
    };

    const entity *deadAddress = nullptr;

    {
        const auto pDoomed = entity_in_storage();

        deadAddress = pDoomed.get();

        scene.add(pDoomed);
    }

    const auto pReused = entity_in_storage();

    REQUIRE(pReused.get() == deadAddress);

    scene.add(pReused);

    mark(*pMaterial);
    scene.draw(FRAME_BUFFER_SIZE);

    REQUIRE_FALSE(nothing_was_drawn());
}

TEST_CASE("**a scene's uniforms reach every material it draws, and a material's own win**",
    "[gdk::webgl1es2_scene]")
{
    initGL();

    const auto pShader = std::make_shared<webgl1es2_shader_program>(R"V0G0N(
    uniform mat4 _MVP;
    uniform float _Ambient;
    uniform vec3 _Sun;
    uniform int _Count;
    attribute highp vec3 a_Position;

    void main() {
        gl_Position = _MVP * vec4(a_Position, 1.0) * _Ambient * float(_Count)
            * vec4(_Sun, 1.0);
    }
    )V0G0N", R"V0G0N(
    void main() { gl_FragColor = vec4(1.0); }
    )V0G0N");

    const auto a_lit_material = [&pShader] {
        return std::make_shared<webgl1es2_material>(pShader, material::face_culling_mode::none,
            material::render_mode::opaque);
    };

    webgl1es2_scene scene(std::make_shared<gl_state>());

    const auto pFirst = a_lit_material();
    const auto pSecond = a_lit_material();

    const auto pFirstEntity = an_entity(pFirst, {0, 0, -10});
    const auto pSecondEntity = an_entity(pSecond, {1, 0, -10});
    const auto pCamera = a_camera();

    scene.add(pFirstEntity);
    scene.add(pSecondEntity);
    scene.add(pCamera);

    const auto read = [&pShader](const char *const aName, const std::size_t aCount) {
        std::vector<GLfloat> out(aCount, -1.0f);

        glGetUniformfv(pShader->handle(), glGetUniformLocation(pShader->handle(), aName),
            &out.front());

        return out;
    };

    SECTION("a value set once on the scene arrives") {
        scene.set_float("_Ambient", 0.5f);
        scene.set_vector3("_Sun", {0.25f, 0.5f, 0.75f});
        scene.set_integer("_Count", 3);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(read("_Ambient", 1).at(0) == Approx(0.5f));

        const auto sun = read("_Sun", 3);

        REQUIRE(sun.at(0) == Approx(0.25f));
        REQUIRE(sun.at(2) == Approx(0.75f));

        GLint count = -1;
        glGetUniformiv(pShader->handle(), glGetUniformLocation(pShader->handle(), "_Count"),
            &count);

        REQUIRE(count == 3);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("a later value replaces the earlier one") {
        scene.set_float("_Ambient", 0.5f);
        scene.set_float("_Ambient", 0.125f);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(read("_Ambient", 1).at(0) == Approx(0.125f));
    }

    SECTION("**a material's own value for the name wins over the scene's**") {
        scene.set_float("_Ambient", 0.5f);

        pFirst->set_float("_Ambient", 0.25f);
        pSecond->set_float("_Ambient", 0.25f);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(read("_Ambient", 1).at(0) == Approx(0.25f));
    }

    SECTION("a name no shader declares is harmless") {
        scene.set_float("_NoSuchUniform", 1.0f);

        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(!webgles_test::glGetError());
    }
}

TEST_CASE("**a scene's vec4 array reaches every material it draws, what is past its end ignored, and a material's "
    "own wins**", "[gdk::webgl1es2_scene]")
{
    initGL();

    const auto pShader = std::make_shared<webgl1es2_shader_program>(R"V0G0N(
    uniform mat4 _MVP;
    uniform vec4 _Shadows[3];
    attribute highp vec3 a_Position;

    void main() {
        gl_Position = _MVP * vec4(a_Position, 1.0) + _Shadows[0] + _Shadows[1] + _Shadows[2];
    }
    )V0G0N", R"V0G0N(
    void main() { gl_FragColor = vec4(1.0); }
    )V0G0N");

    const auto pMaterial = std::make_shared<webgl1es2_material>(pShader, material::face_culling_mode::none,
        material::render_mode::opaque);

    webgl1es2_scene scene(std::make_shared<gl_state>());

    const auto pEntity = an_entity(pMaterial, {0, 0, -10});
    const auto pCamera = a_camera();

    scene.add(pEntity);
    scene.add(pCamera);

    const auto element = [&pShader](const std::size_t aIndex) {
        const auto name = std::string("_Shadows[").append(std::to_string(aIndex)).append("]");

        std::vector<GLfloat> out(4, -1);

        glGetUniformfv(pShader->handle(), glGetUniformLocation(pShader->handle(), name.c_str()), &out.front());

        return out;
    };

    std::vector<vector4_type> shadows{{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}};

    scene.set_vector4_array("_Shadows", shadows);
    shadows[0].x = 99;
    scene.draw(FRAME_BUFFER_SIZE);

    REQUIRE(element(0) == std::vector<GLfloat>{1, 2, 3, 4});
    REQUIRE(element(1) == std::vector<GLfloat>{5, 6, 7, 8});
    REQUIRE(element(2) == std::vector<GLfloat>{9, 10, 11, 12});
    REQUIRE(!webgles_test::glGetError());

    SECTION("**a material's own array for the name wins over the scene's**") {
        const std::vector<vector4_type> own{{-1, -2, -3, -4}};

        pMaterial->set_vector4_array("_Shadows", own);
        scene.draw(FRAME_BUFFER_SIZE);

        REQUIRE(element(0) == std::vector<GLfloat>{-1, -2, -3, -4});
        REQUIRE(element(1) == std::vector<GLfloat>{5, 6, 7, 8});
        REQUIRE(!webgles_test::glGetError());
    }
}

TEST_CASE("**what is drawn behind shows only where something nearer was drawn first**", "[gdk::webgl1es2_scene]") {
    initGL();

    const auto pContext = webgl1es2_context::make();

    const auto pShader = pContext->make_shader(
        "attribute vec3 a_Position; uniform mat4 _MVP; void main(){ gl_Position = _MVP * vec4(a_Position, 1.0); }",
        "uniform mediump vec4 _Color; void main(){ gl_FragColor = _Color; }");

    const auto quad = [&](const float aLeft, const float aRight, const float aBottom, const float aTop,
        const float aZ, const material::render_mode aMode, const vector4_type &aColour) {
        const std::vector<float> positions{
            aLeft, aBottom, aZ,   aRight, aBottom, aZ,   aRight, aTop, aZ,
            aLeft, aBottom, aZ,   aRight, aTop, aZ,   aLeft, aTop, aZ};

        auto pMaterial = pContext->make_material(pShader, aMode);
        pMaterial->set_vector4("_Color", aColour);

        auto pEntity = pContext->make_entity(pContext->make_model(model::usage_hint::upload_once,
            model_data({{"a_Position", {positions, 3}}})), pMaterial);

        pEntity->set_transform(vector3_type::zero, quaternion_type::identity);

        return pEntity;
    };

    const auto pixel_at = [](const int aX, const int aY) {
        std::array<unsigned char, 4> out{};

        glReadPixels(aX, aY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, out.data());

        return out;
    };

    const std::array<unsigned char, 4> RED{255, 0, 0, 255}, GREEN{0, 255, 0, 255}, BLACK{0, 0, 0, 255};

    const auto pScene = pContext->make_scene();

    auto pCamera = pContext->make_camera();
    pCamera->set_perspective_projection(1.0f, 0.1f, 100.0f, 1.0f);
    pCamera->set_transform(vector3_type::zero, quaternion_type::identity);
    pScene->add(pCamera);

    const auto pWall = quad(0, 2, -3, 3, -5, material::render_mode::opaque, {1, 0, 0, 1});
    pScene->add(pWall);

    SECTION("behind the wall it is drawn over it; where nothing is in front of it, nothing is drawn")
    {
        const auto pHidden = quad(-1, 1, -1, 1, -10, material::render_mode::behind, {0, 1, 0, 1});
        pScene->add(pHidden);

        pScene->draw(FRAME_BUFFER_SIZE);

        REQUIRE(pixel_at(220, 150) == GREEN);
        REQUIRE(pixel_at(180, 150) == BLACK);
        REQUIRE(pixel_at(300, 150) == RED);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("in front of the wall it is not drawn at all")
    {
        const auto pNear = quad(0, 1, -0.5f, 0.5f, -3, material::render_mode::behind, {0, 1, 0, 1});
        pScene->add(pNear);

        pScene->draw(FRAME_BUFFER_SIZE);

        REQUIRE(pixel_at(260, 150) == RED);
        REQUIRE(pixel_at(180, 150) == BLACK);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("drawn after what is transparent, so what that draws nearer hides it too")
    {
        const auto pHidden = quad(-1, 1, -1, 1, -10, material::render_mode::behind, {0, 1, 0, 1});
        const auto pPane = quad(-2, 0, -3, 3, -6, material::render_mode::transparent, {0, 0, 1, 1});

        pScene->add(pHidden);
        pScene->add(pPane);

        pScene->draw(FRAME_BUFFER_SIZE);

        REQUIRE(pixel_at(180, 150) == GREEN);
        REQUIRE(pixel_at(220, 150) == GREEN);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("after a frame ending on it, depth is written and tested nearer again, so the next frame is as before")
    {
        const auto pHidden = quad(-1, 1, -1, 1, -10, material::render_mode::behind, {0, 1, 0, 1});
        pScene->add(pHidden);

        pScene->draw(FRAME_BUFFER_SIZE);

        GLboolean writing = GL_FALSE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &writing);

        GLint function = 0;
        glGetIntegerv(GL_DEPTH_FUNC, &function);

        REQUIRE(writing == GL_TRUE);
        REQUIRE(function == GL_LESS);
        REQUIRE(!webgles_test::glGetError());
    }

    SECTION("taken out, it is not drawn")
    {
        const auto pHidden = quad(-1, 1, -1, 1, -10, material::render_mode::behind, {0, 1, 0, 1});
        pScene->add(pHidden);
        pScene->remove(pHidden);

        pScene->draw(FRAME_BUFFER_SIZE);

        REQUIRE(pixel_at(220, 150) == RED);
        REQUIRE(!webgles_test::glGetError());
    }
}
