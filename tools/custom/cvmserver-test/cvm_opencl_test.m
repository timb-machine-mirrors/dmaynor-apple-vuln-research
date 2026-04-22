// cvm_opencl_test.m — Trigger CVMServer via OpenCL to observe AMFI chain
// CVMServer handles OpenGL/OpenCL shader compilation, NOT Metal.
// Metal uses MTLCompilerService instead.
//
// Build:
//   clang -framework Foundation -framework OpenCL -fobjc-arc \
//     -o cvm_opencl_test cvm_opencl_test.m
//
// Usage:
//   ./cvm_opencl_test

#import <Foundation/Foundation.h>
#include <OpenCL/opencl.h>
#include <stdio.h>

static void snapshotCVMS(const char *label) {
    printf("[CVMS] --- %s ---\n", label);
    system("ls -la /private/var/db/CVMS/ 2>/dev/null");
    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== CVMServer OpenCL → AMFI Chain Observer ===\n");
        printf("PID: %d\n", getpid());

        // Snapshot BEFORE
        snapshotCVMS("BEFORE OpenCL compile");

        // Get GPU device
        cl_device_id device_id = NULL;
        cl_uint num_devices = 0;
        cl_int err;

        err = clGetDeviceIDs(NULL, CL_DEVICE_TYPE_GPU, 1, &device_id, &num_devices);
        if (err != CL_SUCCESS || num_devices == 0) {
            printf("[ERROR] No GPU OpenCL device: err=%d, devices=%u\n", err, num_devices);
            // Try CPU fallback
            err = clGetDeviceIDs(NULL, CL_DEVICE_TYPE_CPU, 1, &device_id, &num_devices);
            if (err != CL_SUCCESS) {
                printf("[ERROR] No OpenCL device at all: err=%d\n", err);
                return 1;
            }
            printf("[INFO] Using CPU OpenCL device\n");
        }

        // Get device name
        char name[256];
        clGetDeviceInfo(device_id, CL_DEVICE_NAME, sizeof(name), name, NULL);
        printf("[OPENCL] Device: %s\n", name);

        // Create context
        cl_context ctx = clCreateContext(NULL, 1, &device_id, NULL, NULL, &err);
        if (err != CL_SUCCESS) {
            printf("[ERROR] clCreateContext failed: %d\n", err);
            return 1;
        }

        // Trivial kernel
        const char *src =
            "__kernel void double_vals(__global float *data) {\n"
            "    int i = get_global_id(0);\n"
            "    data[i] = data[i] * 2.0f;\n"
            "}\n";

        printf("[OPENCL] Compiling kernel...\n");

        cl_program program = clCreateProgramWithSource(ctx, 1, &src, NULL, &err);
        if (err != CL_SUCCESS) {
            printf("[ERROR] clCreateProgramWithSource failed: %d\n", err);
            return 1;
        }

        err = clBuildProgram(program, 1, &device_id, NULL, NULL, NULL);
        if (err != CL_SUCCESS) {
            printf("[ERROR] clBuildProgram failed: %d\n", err);
            char log[4096];
            clGetProgramBuildInfo(program, device_id, CL_PROGRAM_BUILD_LOG,
                                 sizeof(log), log, NULL);
            printf("[ERROR] Build log: %s\n", log);
            return 1;
        }

        printf("[OPENCL] Kernel compiled successfully!\n");

        // Brief pause for CVMServer to finish
        usleep(500000);

        // Snapshot AFTER
        snapshotCVMS("AFTER OpenCL compile");

        // Check for CVMServer connections
        printf("[INFO] CVMServer lsof:\n");
        system("sudo lsof -p $(pgrep CVMServer) 2>/dev/null | grep -E 'CVMS|amfi|AMFI|mach' | head -20");

        // Cleanup
        clReleaseProgram(program);
        clReleaseContext(ctx);

        printf("=== Test complete ===\n");
    }
    return 0;
}
