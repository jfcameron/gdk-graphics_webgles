// © Joseph Cameron - MIT License

#include <gdk/graphics/exception.h>
#include <gdk/graphics/webgl1es2_material.h>


using namespace gdk;
using namespace gdk::graphics;

static inline void setface_culling_mode(const material::face_culling_mode aMode) {
    if (aMode == material::face_culling_mode::none) {
        glDisable(GL_CULL_FACE);
        return;
    }

    glEnable(GL_CULL_FACE);
    switch(aMode) {
        case material::face_culling_mode::front: glCullFace(GL_FRONT); return;
        case material::face_culling_mode::back: glCullFace(GL_BACK); return;
        case material::face_culling_mode::front_and_back: glCullFace(GL_FRONT_AND_BACK); return;
        default: break;
    }
    throw exception("unhandled faceculling mode");
}

static inline void setRenderMode(const material::render_mode aRenderMode) {
    const bool behind = aRenderMode == material::render_mode::behind;

    glDepthMask(aRenderMode == material::render_mode::additive || behind ? GL_FALSE : GL_TRUE);
    glDepthFunc(behind ? GL_GREATER : GL_LESS);

    if (aRenderMode == material::render_mode::opaque) {
        glDisable(GL_BLEND);
        return;
    }

    glEnable(GL_BLEND);
    switch(aRenderMode) {
        case material::render_mode::transparent:
        case material::render_mode::behind:
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); return;
        case material::render_mode::additive:
            glBlendFunc(GL_SRC_ALPHA, GL_ONE); return;
        default: break;
    }
    throw exception("unhandled render mode");
}

webgl1es2_material::webgl1es2_material(shader_ptr_type pShader,
    material::face_culling_mode aFaceCullingMode,
    material::render_mode aRenderMode)
: m_pShaderProgram(pShader)
, m_FaceCullMode(aFaceCullingMode)
, m_RenderMode(aRenderMode)
{
    if (m_pShaderProgram) assign(m_vector4s, "_Color", vector4_type(1, 1, 1, 1));
}

material::render_mode webgl1es2_material::get_render_mode() const {
    return m_RenderMode;
}

void webgl1es2_material::activate(gl_state &aState) {
    aState.count_material();
    setface_culling_mode(m_FaceCullMode);
    setRenderMode(m_RenderMode);
    m_pShaderProgram->useProgram(aState);

    aState.begin_material();

    const auto upload = [this](const auto &aCollection) {
        for (const auto &[name, each] : aCollection)
            m_pShaderProgram->set_uniform(each.location, each.value);
    };

    upload(m_Integers);
    upload(m_Integer2s);
    upload(m_Integer3s);
    upload(m_Integer4s);

    upload(m_Floats);
    upload(m_Vector2s);
    upload(m_vector3s);
    upload(m_vector4s);

    upload(m_IntVector2Arrays);
    upload(m_Vector4Arrays);

    for (const auto &[name, pTexture] : m_Textures) m_pShaderProgram->try_set_uniform(name, *pTexture, aState);

    for (const auto &[name, pVolume] : m_VolumeTextures) {
        m_pShaderProgram->try_set_uniform(name, pVolume->packed(), aState);
        m_pShaderProgram->try_set_uniform(name + "_Size", static_cast<GLfloat>(pVolume->length()));
        m_pShaderProgram->try_set_uniform(name + "_Wrap", pVolume->wrap());
        m_pShaderProgram->try_set_uniform(name + "_Smooth", pVolume->smooth() ? 1.0f : 0.0f);
    }
}

webgl1es2_material::shader_ptr_type webgl1es2_material::getShaderProgram() {
    return m_pShaderProgram;
}

void webgl1es2_material::set_texture(const std::string_view aName, const texture_ptr_type aValue) {
    if (const auto found = m_VolumeTextures.find(aName); found != m_VolumeTextures.end()) m_VolumeTextures.erase(found);

    if (!aValue) {
        if (const auto found = m_Textures.find(aName); found != m_Textures.end()) m_Textures.erase(found);

        return;
    }

    auto pTexture = std::dynamic_pointer_cast<webgl1es2_texture>(aValue);

    if (!pTexture) throw exception("webgl1es2_material::set_texture: the texture was made by another kind of context");

    m_Textures[std::string(aName)] = std::move(pTexture);
}

void webgl1es2_material::set_volume_texture(const std::string_view aName, const volume_texture_ptr_type aValue) {
    if (const auto found = m_Textures.find(aName); found != m_Textures.end()) m_Textures.erase(found);

    if (!aValue) {
        if (const auto found = m_VolumeTextures.find(aName); found != m_VolumeTextures.end())
            m_VolumeTextures.erase(found);

        return;
    }

    auto pVolume = std::dynamic_pointer_cast<webgl1es2_volume_texture>(aValue);

    if (!pVolume)
        throw exception("webgl1es2_material::set_volume_texture: the volume was made by another kind of context");

    m_VolumeTextures[std::string(aName)] = std::move(pVolume);
}

void webgl1es2_material::set_float(const std::string_view aName, float aValue) {
    assign(m_Floats, aName, aValue);
}

void webgl1es2_material::set_vector2(const std::string_view aName, vector2_type aValue) {
    assign(m_Vector2s, aName, aValue);
}

void webgl1es2_material::set_vector3(const std::string_view aName, vector3_type aValue) {
    assign(m_vector3s, aName, aValue);
}

void webgl1es2_material::set_vector4(const std::string_view aName, vector4_type aValue) {
    assign(m_vector4s, aName, aValue);
}

void webgl1es2_material::set_vector4(const std::string_view aName, const color &aValue) {
    assign(m_vector4s, aName, vector4_type(aValue.r, aValue.g, aValue.b, aValue.a));
}

void webgl1es2_material::set_integer(const std::string_view aName, int aValue) {
    assign(m_Integers, aName, aValue);
}

void webgl1es2_material::set_integer2(const std::string_view aName, int aValue1, int aValue2) {
    assign(m_Integer2s, aName, intvector2_type(aValue1, aValue2));
}

void webgl1es2_material::set_integer3(const std::string_view aName, int aValue1, int aValue2, int aValue3) {
    assign(m_Integer3s, aName, intvector3_type(aValue1, aValue2, aValue3));
}

void webgl1es2_material::set_integer4(const std::string_view aName, int aValue1, int aValue2, int aValue3, int aValue4) {
    assign(m_Integer4s, aName, intvector4_type(aValue1, aValue2, aValue3, aValue4));
}

void webgl1es2_material::set_int_vector2_array(const std::string_view aName, const std::vector<intvector2_type> &aValue) {
    assign(m_IntVector2Arrays, aName, aValue);
}

void webgl1es2_material::set_vector4_array(const std::string_view aName, const std::span<const vector4_type> aValue) {
    auto found = m_Vector4Arrays.find(aName);

    if (found == m_Vector4Arrays.end()) {
        found = m_Vector4Arrays.emplace(aName, uniform<std::vector<vector4_type>>{}).first;
        found->second.location = m_pShaderProgram->uniform_location(found->first);
    }

    found->second.value.assign(aValue.begin(), aValue.end());
}
