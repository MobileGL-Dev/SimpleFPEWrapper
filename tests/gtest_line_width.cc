// SimpleFPEWrapper - tests/gtest_line_width.cc
// Copyright (c) 2026 MobileGL-Dev
// Licensed under the GNU Lesser General Public License v3.0:
//   https://www.gnu.org/licenses/gpl-3.0.txt
//   https://www.gnu.org/licenses/lgpl-3.0.txt
// SPDX-License-Identifier: LGPL-3.0-only
// End of Source File Header

// glLineWidth keeps its GL 2.1 contract over every backend: any positive
// width is accepted and GL_LINE_WIDTH reports it as set; widths the backend
// cannot draw are clamped to its range. A forward-compatible desktop context
// raises GL_INVALID_VALUE above 1.0 instead, which the wrapper must not pass
// on - Minecraft 1.12.2 sets 2.0 for its block outline every frame.

#include "sfpew_gtest.h"

using namespace sfpew_test;

namespace {

constexpr GLenum GL_NO_ERROR_ = 0;
constexpr GLenum GL_INVALID_VALUE_ = 0x0501;
constexpr GLenum GL_LINE_WIDTH_ = 0x0B21;
constexpr GLenum GL_LINE_WIDTH_RANGE_ = 0x0B22;
constexpr GLenum GL_ALIASED_LINE_WIDTH_RANGE_ = 0x846E;

struct LineWidthApi {
    explicit LineWidthApi(ContextTest* test)
        : line_width(test->Get<void (*)(GLfloat)>("glLineWidth")),
          get_floatv(test->Get<void (*)(GLenum, GLfloat*)>("glGetFloatv")),
          get_error(test->Get<GLenum (*)()>("glGetError")) {}

    GLfloat Width() const {
        GLfloat value = -1.0f;
        get_floatv(GL_LINE_WIDTH_, &value);
        return value;
    }

    void (*line_width)(GLfloat);
    void (*get_floatv)(GLenum, GLfloat*);
    GLenum (*get_error)();
};

// The GL 2.1 contract, on whatever context the fixture made.
void ExpectLegacyContract(ContextTest* test) {
    LineWidthApi gl(test);
    while (gl.get_error() != GL_NO_ERROR_) {}

    gl.line_width(2.0f);
    EXPECT_EQ(gl.get_error(), GL_NO_ERROR_) << "GL 2.1 accepts any positive width";
    EXPECT_FLOAT_EQ(gl.Width(), 2.0f) << "GL_LINE_WIDTH reports the width as set";
    gl.line_width(2.0f); // the same again, through the redundancy filter
    EXPECT_EQ(gl.get_error(), GL_NO_ERROR_);

    gl.line_width(0.0f);
    EXPECT_EQ(gl.get_error(), GL_INVALID_VALUE_);
    gl.line_width(-1.0f);
    EXPECT_EQ(gl.get_error(), GL_INVALID_VALUE_);
    EXPECT_FLOAT_EQ(gl.Width(), 2.0f) << "a refused width leaves the state alone";

    gl.line_width(1.0f);
    EXPECT_EQ(gl.get_error(), GL_NO_ERROR_);
    EXPECT_FLOAT_EQ(gl.Width(), 1.0f);

    GLfloat range[2] = {0.0f, 0.0f};
    gl.get_floatv(GL_LINE_WIDTH_RANGE_, range);
    EXPECT_GE(range[0], 0.0f);
    EXPECT_GE(range[1], 1.0f);
    EXPECT_LE(range[0], range[1]);
    EXPECT_EQ(gl.get_error(), GL_NO_ERROR_);
}

} // namespace

class LineWidthTest : public ContextTest {};

TEST_F(LineWidthTest, PositiveWidthsAreAcceptedAndReportedAsSet) { ExpectLegacyContract(this); }

class LineWidthDesktopTest : public DesktopContextTest {};

TEST_F(LineWidthDesktopTest, PositiveWidthsAreAcceptedAndReportedAsSet) {
    ExpectLegacyContract(this);
}

// The fixture's core context, re-made forward-compatible: the backend that
// refuses wide lines outright. Made before the wrapper first looks at the
// backend, since it decides that once per process.
class LineWidthForwardCompatibleTest : public DesktopContextTest {
protected:
    void SetUp() override {
        DesktopContextTest::SetUp();
        if (IsSkipped() || HasFatalFailure()) return;
        eglMakeCurrent(display(), EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        const EGLint attribs[] = {EGL_CONTEXT_MAJOR_VERSION,
                                  3,
                                  EGL_CONTEXT_MINOR_VERSION,
                                  3,
                                  EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                  EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                  EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE,
                                  EGL_TRUE,
                                  EGL_NONE};
        forward_compatible_ = eglCreateContext(display(), config(), EGL_NO_CONTEXT, attribs);
        if (forward_compatible_ == EGL_NO_CONTEXT) GTEST_SKIP() << "no forward-compatible context";
        ASSERT_TRUE(eglMakeCurrent(display(), surface(), surface(), forward_compatible_));
    }

    void TearDown() override {
        if (forward_compatible_ != EGL_NO_CONTEXT) {
            eglMakeCurrent(display(), EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroyContext(display(), forward_compatible_);
        }
        DesktopContextTest::TearDown();
    }

private:
    EGLContext forward_compatible_ = EGL_NO_CONTEXT;
};

TEST_F(LineWidthForwardCompatibleTest, WideLinesAreClampedNotRefused) {
    ExpectLegacyContract(this);

    // What the backend can actually draw here is 1.0, and that is what the
    // ranges say.
    LineWidthApi gl(this);
    GLfloat range[2] = {0.0f, 0.0f};
    gl.get_floatv(GL_LINE_WIDTH_RANGE_, range);
    EXPECT_FLOAT_EQ(range[1], 1.0f);
    gl.get_floatv(GL_ALIASED_LINE_WIDTH_RANGE_, range);
    EXPECT_FLOAT_EQ(range[1], 1.0f);

    gl.line_width(5.0f);
    EXPECT_EQ(gl.get_error(), GL_NO_ERROR_);
    EXPECT_FLOAT_EQ(gl.Width(), 5.0f);
}
