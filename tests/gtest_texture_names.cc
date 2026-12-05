// SimpleFPEWrapper - tests/gtest_texture_names.cc
// Copyright (c) 2026 MobileGL-Dev
// Licensed under the GNU Lesser General Public License v3.0:
//   https://www.gnu.org/licenses/gpl-3.0.txt
//   https://www.gnu.org/licenses/lgpl-3.0.txt
// SPDX-License-Identifier: LGPL-3.0-only
// End of Source File Header

// Texture names the app never generated, or already deleted, over a core
// profile (texture_names.cpp). GL 2.1 binds such a name to a new texture; a
// core backend refuses it, so the wrapper stands a backend texture in for it.
// What the app sees has to be GL 2.1 throughout: the bind succeeds, the
// texture gets its own storage, every query answers the app's name, and the
// stand-in never leaks into another name.

#include "sfpew_gtest.h"

#include <algorithm>
#include <vector>

using namespace sfpew_test;
using sfpew_test::DesktopContextTest;

namespace {

constexpr GLenum GL_NO_ERROR_ = 0;
constexpr GLenum GL_TEXTURE_2D_ = 0x0DE1;
constexpr GLenum GL_TEXTURE_BINDING_2D_ = 0x8069;
constexpr GLenum GL_RGBA_ = 0x1908;
constexpr GLenum GL_RGBA8_ = 0x8058;
constexpr GLenum GL_UNSIGNED_BYTE_ = 0x1401;
constexpr GLenum GL_TEXTURE_MIN_FILTER_ = 0x2801;
constexpr GLenum GL_NEAREST_ = 0x2600;
constexpr GLenum GL_FRAMEBUFFER_ = 0x8D40;
constexpr GLenum GL_COLOR_ATTACHMENT0_ = 0x8CE0;
constexpr GLenum GL_FRAMEBUFFER_COMPLETE_ = 0x8CD5;
constexpr GLenum GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE_ = 0x8CD0;
constexpr GLenum GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME_ = 0x8CD1;
constexpr GLenum GL_TEXTURE_ = 0x1702;
constexpr GLenum GL_COLOR_BUFFER_BIT_ = 0x4000;

class TextureNamesTest : public DesktopContextTest {
protected:
    void SetUp() override {
        DesktopContextTest::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        // Through the wrapper, so it knows the context is current.
        using MakeCurrentFn = EGLBoolean (*)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
        auto wrapper_make_current = Get<MakeCurrentFn>("eglMakeCurrent");
        ASSERT_TRUE(wrapper_make_current(display(), surface(), surface(), eglGetCurrentContext()));

        get_error = Get<GLenum (*)()>("glGetError");
        gen_textures = Get<void (*)(GLsizei, GLuint*)>("glGenTextures");
        delete_textures = Get<void (*)(GLsizei, const GLuint*)>("glDeleteTextures");
        bind_texture = Get<void (*)(GLenum, GLuint)>("glBindTexture");
        is_texture = Get<GLboolean (*)(GLuint)>("glIsTexture");
        tex_image = Get<void (*)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum,
                                 const void*)>("glTexImage2D");
        tex_parameteri = Get<void (*)(GLenum, GLenum, GLint)>("glTexParameteri");
        get_tex_image = Get<void (*)(GLenum, GLint, GLenum, GLenum, void*)>("glGetTexImage");
        get_integerv = Get<void (*)(GLenum, GLint*)>("glGetIntegerv");
        while (get_error() != GL_NO_ERROR_) {}
    }

    // A 1x1 texture of one color on the bound 2D target.
    void Upload(GLubyte r, GLubyte g, GLubyte b) {
        const GLubyte texel[4] = {r, g, b, 255};
        tex_image(GL_TEXTURE_2D_, 0, GL_RGBA8_, 1, 1, 0, GL_RGBA_, GL_UNSIGNED_BYTE_, texel);
        tex_parameteri(GL_TEXTURE_2D_, GL_TEXTURE_MIN_FILTER_, GL_NEAREST_);
    }

    // The bound 2D texture's one texel, read back from the texture itself.
    std::vector<GLubyte> Texel() {
        std::vector<GLubyte> texel(4, 0);
        get_tex_image(GL_TEXTURE_2D_, 0, GL_RGBA_, GL_UNSIGNED_BYTE_, texel.data());
        return texel;
    }

    GLint Bound2D() {
        GLint value = -1;
        get_integerv(GL_TEXTURE_BINDING_2D_, &value);
        return value;
    }

    GLenum (*get_error)() = nullptr;
    void (*gen_textures)(GLsizei, GLuint*) = nullptr;
    void (*delete_textures)(GLsizei, const GLuint*) = nullptr;
    void (*bind_texture)(GLenum, GLuint) = nullptr;
    GLboolean (*is_texture)(GLuint) = nullptr;
    void (*tex_image)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) =
        nullptr;
    void (*tex_parameteri)(GLenum, GLenum, GLint) = nullptr;
    void (*get_tex_image)(GLenum, GLint, GLenum, GLenum, void*) = nullptr;
    void (*get_integerv)(GLenum, GLint*) = nullptr;
};

} // namespace

// Minecraft 1.12.2's TextureUtil: generate, delete, then bind the same name
// and upload. Over a core backend without the stand-in the bind failed and
// the upload went to whatever was bound before.
TEST_F(TextureNamesTest, RebindingADeletedNameGivesItItsOwnStorage) {
    GLuint first = 0;
    gen_textures(1, &first);
    ASSERT_NE(first, 0u);
    bind_texture(GL_TEXTURE_2D_, first);
    Upload(255, 0, 0);
    bind_texture(GL_TEXTURE_2D_, 0);

    GLuint reused = 0;
    gen_textures(1, &reused);
    ASSERT_NE(reused, 0u);
    delete_textures(1, &reused);
    EXPECT_EQ(is_texture(reused), GL_FALSE_);

    bind_texture(GL_TEXTURE_2D_, reused);
    EXPECT_EQ(get_error(), GL_NO_ERROR_) << "binding a deleted name is legal in GL 2.1";
    Upload(0, 255, 0);
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
    EXPECT_EQ(is_texture(reused), GL_TRUE_);
    EXPECT_EQ(Bound2D(), static_cast<GLint>(reused)) << "the query answers the app's name";
    EXPECT_EQ(Texel(), (std::vector<GLubyte>{0, 255, 0, 255}));

    // The texture bound before was not written by the second upload.
    bind_texture(GL_TEXTURE_2D_, first);
    EXPECT_EQ(Texel(), (std::vector<GLubyte>{255, 0, 0, 255}));

    // Rebinding the reused name finds the same stand-in again.
    bind_texture(GL_TEXTURE_2D_, reused);
    EXPECT_EQ(Texel(), (std::vector<GLubyte>{0, 255, 0, 255}));
    EXPECT_EQ(get_error(), GL_NO_ERROR_);

    const GLuint both[2] = {first, reused};
    delete_textures(2, both);
    EXPECT_EQ(is_texture(first), GL_FALSE_);
    EXPECT_EQ(is_texture(reused), GL_FALSE_);
    EXPECT_EQ(Bound2D(), 0) << "deleting the bound texture unbinds it";
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
}

// A name the app made up, never generated.
TEST_F(TextureNamesTest, BindingAnUngeneratedNameCreatesATexture) {
    const GLuint invented = 4321;
    ASSERT_EQ(is_texture(invented), GL_FALSE_);
    bind_texture(GL_TEXTURE_2D_, invented);
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
    EXPECT_EQ(is_texture(invented), GL_TRUE_);
    EXPECT_EQ(Bound2D(), static_cast<GLint>(invented));
    Upload(0, 0, 255);
    EXPECT_EQ(Texel(), (std::vector<GLubyte>{0, 0, 255, 255}));

    delete_textures(1, &invented);
    EXPECT_EQ(is_texture(invented), GL_FALSE_);
    EXPECT_EQ(Bound2D(), 0);
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
}

// Names generated while the app uses a name as an alias never collide with
// it, and the stand-in is invisible under its own backend name.
TEST_F(TextureNamesTest, GeneratedNamesNeverCollideWithAnAliasName) {
    GLuint base = 0;
    gen_textures(1, &base);
    ASSERT_NE(base, 0u);
    // The names a driver is most likely to hand out next.
    std::vector<GLuint> claimed;
    for (GLuint i = 1; i <= 4; ++i) claimed.push_back(base + i);
    for (GLuint name : claimed) {
        bind_texture(GL_TEXTURE_2D_, name);
        Upload(static_cast<GLubyte>(name), 0, 0);
    }
    bind_texture(GL_TEXTURE_2D_, 0);
    ASSERT_EQ(get_error(), GL_NO_ERROR_);

    std::vector<GLuint> fresh(32, 0);
    gen_textures(static_cast<GLsizei>(fresh.size()), fresh.data());
    for (GLuint name : fresh) {
        ASSERT_NE(name, 0u);
        EXPECT_EQ(std::count(claimed.begin(), claimed.end(), name), 0)
            << "generated " << name << ", which the app already uses";
        EXPECT_EQ(std::count(fresh.begin(), fresh.end(), name), 1);
        EXPECT_NE(name, base);
    }

    // The claimed names still hold their own contents, generated textures
    // can be filled independently, and deleting one leaves the others.
    for (GLuint name : fresh) {
        bind_texture(GL_TEXTURE_2D_, name);
        Upload(0, 0, 1);
    }
    delete_textures(static_cast<GLsizei>(fresh.size()), fresh.data());
    for (GLuint name : claimed) {
        bind_texture(GL_TEXTURE_2D_, name);
        EXPECT_EQ(Texel(), (std::vector<GLubyte>{static_cast<GLubyte>(name), 0, 0, 255}))
            << "name " << name;
    }
    delete_textures(static_cast<GLsizei>(claimed.size()), claimed.data());
    delete_textures(1, &base);
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
}

// A framebuffer attachment takes the app's name and reports it back.
TEST_F(TextureNamesTest, FramebufferAttachmentTranslatesBothWays) {
    auto gen_framebuffers = Get<void (*)(GLsizei, GLuint*)>("glGenFramebuffers");
    auto bind_framebuffer = Get<void (*)(GLenum, GLuint)>("glBindFramebuffer");
    auto delete_framebuffers = Get<void (*)(GLsizei, const GLuint*)>("glDeleteFramebuffers");
    auto attach = Get<void (*)(GLenum, GLenum, GLenum, GLuint, GLint)>("glFramebufferTexture2D");
    auto attach_ext =
        Get<void (*)(GLenum, GLenum, GLenum, GLuint, GLint)>("glFramebufferTexture2DEXT");
    EXPECT_EQ(reinterpret_cast<void*>(attach), reinterpret_cast<void*>(attach_ext));
    auto status = Get<GLenum (*)(GLenum)>("glCheckFramebufferStatus");
    auto attachment_parameter =
        Get<void (*)(GLenum, GLenum, GLenum, GLint*)>("glGetFramebufferAttachmentParameteriv");
    auto clear_color = Get<void (*)(GLfloat, GLfloat, GLfloat, GLfloat)>("glClearColor");
    auto clear = Get<void (*)(GLbitfield)>("glClear");

    const GLuint invented = 9876;
    bind_texture(GL_TEXTURE_2D_, invented);
    Upload(0, 0, 0);
    bind_texture(GL_TEXTURE_2D_, 0);

    GLuint fbo = 0;
    gen_framebuffers(1, &fbo);
    bind_framebuffer(GL_FRAMEBUFFER_, fbo);
    attach(GL_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_, GL_TEXTURE_2D_, invented, 0);
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
    EXPECT_EQ(status(GL_FRAMEBUFFER_), GL_FRAMEBUFFER_COMPLETE_);

    GLint type = 0, name = 0;
    attachment_parameter(GL_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_,
                         GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE_, &type);
    attachment_parameter(GL_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_,
                         GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME_, &name);
    EXPECT_EQ(type, static_cast<GLint>(GL_TEXTURE_));
    EXPECT_EQ(name, static_cast<GLint>(invented));

    // Rendering into it lands in the app's texture.
    clear_color(1.0f, 0.0f, 1.0f, 1.0f);
    clear(GL_COLOR_BUFFER_BIT_);
    bind_framebuffer(GL_FRAMEBUFFER_, 0);
    bind_texture(GL_TEXTURE_2D_, invented);
    EXPECT_EQ(Texel(), (std::vector<GLubyte>{255, 0, 255, 255}));

    delete_framebuffers(1, &fbo);
    delete_textures(1, &invented);
    EXPECT_EQ(get_error(), GL_NO_ERROR_);
}
