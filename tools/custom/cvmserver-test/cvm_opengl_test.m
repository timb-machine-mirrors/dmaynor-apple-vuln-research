// cvm_opengl_test.m — Trigger CVMServer via OpenGL GLSL to observe AMFI chain
// OpenGL shader compilation should go through CVMServer's full path
// including the cvmsCodeSignObjectFileImageFromElem function.
//
// Build:
//   clang -framework Foundation -framework OpenGL -framework GLUT -fobjc-arc \
//     -Wno-deprecated -o cvm_opengl_test cvm_opengl_test.m
//
// Usage:
//   ./cvm_opengl_test

#import <Foundation/Foundation.h>
#include <OpenGL/gl3.h>
#include <OpenGL/OpenGL.h>
#include <stdio.h>
#include <stdlib.h>

static void snapshotCVMS(const char *label) {
    printf("[CVMS] --- %s ---\n", label);
    system("ls -latr /private/var/db/CVMS/ 2>/dev/null");
    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== CVMServer OpenGL → AMFI Chain Observer ===\n");
        printf("PID: %d\n", getpid());

        // Snapshot BEFORE
        snapshotCVMS("BEFORE OpenGL compile");

        // Create an OpenGL pixel format and context
        CGLPixelFormatAttribute attrs[] = {
            kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)kCGLOGLPVersion_3_2_Core,
            kCGLPFAAccelerated,
            0
        };
        CGLPixelFormatObj pf;
        GLint npix;
        CGLError err = CGLChoosePixelFormat(attrs, &pf, &npix);
        if (err != kCGLNoError) {
            printf("[ERROR] CGLChoosePixelFormat failed: %d\n", err);
            return 1;
        }

        CGLContextObj ctx;
        err = CGLCreateContext(pf, NULL, &ctx);
        CGLDestroyPixelFormat(pf);
        if (err != kCGLNoError) {
            printf("[ERROR] CGLCreateContext failed: %d\n", err);
            return 1;
        }

        CGLSetCurrentContext(ctx);
        printf("[OPENGL] Renderer: %s\n", glGetString(GL_RENDERER));
        printf("[OPENGL] Version: %s\n", glGetString(GL_VERSION));

        // Vertex shader
        const char *vsSrc =
            "#version 330 core\n"
            "in vec3 position;\n"
            "void main() {\n"
            "    gl_Position = vec4(position, 1.0);\n"
            "}\n";

        // Fragment shader
        const char *fsSrc =
            "#version 330 core\n"
            "out vec4 fragColor;\n"
            "void main() {\n"
            "    fragColor = vec4(1.0, 0.0, 0.0, 1.0);\n"
            "}\n";

        printf("[OPENGL] Compiling vertex shader...\n");
        GLuint vs = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vs, 1, &vsSrc, NULL);
        glCompileShader(vs);

        GLint status;
        glGetShaderiv(vs, GL_COMPILE_STATUS, &status);
        if (!status) {
            char log[512];
            glGetShaderInfoLog(vs, sizeof(log), NULL, log);
            printf("[ERROR] Vertex shader: %s\n", log);
            return 1;
        }
        printf("[OPENGL] Vertex shader compiled OK\n");

        printf("[OPENGL] Compiling fragment shader...\n");
        GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fs, 1, &fsSrc, NULL);
        glCompileShader(fs);
        glGetShaderiv(fs, GL_COMPILE_STATUS, &status);
        if (!status) {
            char log[512];
            glGetShaderInfoLog(fs, sizeof(log), NULL, log);
            printf("[ERROR] Fragment shader: %s\n", log);
            return 1;
        }
        printf("[OPENGL] Fragment shader compiled OK\n");

        // Link program
        printf("[OPENGL] Linking program...\n");
        GLuint prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        glGetProgramiv(prog, GL_LINK_STATUS, &status);
        if (!status) {
            char log[512];
            glGetProgramInfoLog(prog, sizeof(log), NULL, log);
            printf("[ERROR] Link: %s\n", log);
            return 1;
        }
        printf("[OPENGL] Program linked OK\n");

        // Use the program to force full compilation
        glUseProgram(prog);
        glFlush();

        // Brief pause for CVMServer
        usleep(1000000);

        // Snapshot AFTER
        snapshotCVMS("AFTER OpenGL compile");

        // Check CVMServer
        printf("[INFO] CVMServer lsof (filtered):\n");
        system("sudo lsof -p $(pgrep CVMServer) 2>/dev/null");

        // Cleanup
        glDeleteProgram(prog);
        glDeleteShader(vs);
        glDeleteShader(fs);
        CGLSetCurrentContext(NULL);
        CGLDestroyContext(ctx);

        printf("=== Test complete ===\n");
    }
    return 0;
}
