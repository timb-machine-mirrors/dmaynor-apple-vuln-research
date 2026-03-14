// camera_frame_capture.m — Test if actual camera frames are captured without TCC
// Build: clang -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo -fobjc-arc -o camera_frame_capture camera_frame_capture.m

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

@interface FrameCapture : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
@property (nonatomic) int frameCount;
@property (nonatomic) BOOL gotFrame;
@property (nonatomic) int width;
@property (nonatomic) int height;
@property (nonatomic) uint32_t pixelFormat;
@property (nonatomic) size_t dataSize;
@property (nonatomic) BOOL hasNonZeroData;
@end

@implementation FrameCapture

- (void)captureOutput:(AVCaptureOutput *)output
    didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
    fromConnection:(AVCaptureConnection *)connection {

    self.frameCount++;

    if (!self.gotFrame) {
        CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
        if (imageBuffer) {
            self.width = (int)CVPixelBufferGetWidth(imageBuffer);
            self.height = (int)CVPixelBufferGetHeight(imageBuffer);
            self.pixelFormat = CVPixelBufferGetPixelFormatType(imageBuffer);
            self.dataSize = CVPixelBufferGetDataSize(imageBuffer);

            // Lock and check if data is non-zero
            CVPixelBufferLockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
            void *baseAddr = CVPixelBufferGetBaseAddress(imageBuffer);
            if (baseAddr) {
                size_t bytesPerRow = CVPixelBufferGetBytesPerRow(imageBuffer);
                // Check first 1KB for non-zero data
                uint8_t *data = (uint8_t *)baseAddr;
                size_t checkLen = MIN(1024, bytesPerRow * self.height);
                for (size_t i = 0; i < checkLen; i++) {
                    if (data[i] != 0) {
                        self.hasNonZeroData = YES;
                        break;
                    }
                }

                printf("  Frame %d: %dx%d, format=0x%x, dataSize=%zu, bytesPerRow=%zu\n",
                       self.frameCount, self.width, self.height,
                       self.pixelFormat, self.dataSize, bytesPerRow);
                printf("    baseAddr=%p, hasNonZeroData=%s\n",
                       baseAddr, self.hasNonZeroData ? "YES" : "NO");

                // Print first 32 bytes of pixel data
                printf("    first 32 bytes: ");
                for (int i = 0; i < MIN(32, (int)checkLen); i++) {
                    printf("%02x", data[i]);
                }
                printf("\n");
            } else {
                printf("  Frame %d: imageBuffer present but baseAddr=NULL\n", self.frameCount);
            }
            CVPixelBufferLockBaseAddress(imageBuffer, 0);
            self.gotFrame = YES;
        } else {
            CMFormatDescriptionRef formatDesc = CMSampleBufferGetFormatDescription(sampleBuffer);
            if (formatDesc) {
                printf("  Frame %d: no imageBuffer, formatDesc present\n", self.frameCount);
            } else {
                printf("  Frame %d: no imageBuffer, no formatDesc\n", self.frameCount);
            }
        }
    }
}

- (void)captureOutput:(AVCaptureOutput *)output
    didDropSampleBuffer:(CMSampleBufferRef)sampleBuffer
    fromConnection:(AVCaptureConnection *)connection {
    printf("  Dropped frame\n");
}

@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("Camera Frame Capture Test (Without TCC)\n");
        printf("========================================\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        // Check TCC status
        AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
        printf("TCC Camera status: %d (%s)\n\n",
               (int)status,
               status == 0 ? "NotDetermined" :
               status == 1 ? "Restricted" :
               status == 2 ? "Denied" :
               status == 3 ? "Authorized" : "Unknown");

        AVCaptureDevice *device = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
        if (!device) {
            printf("No camera device available\n");
            return 1;
        }
        printf("Camera: %s\n", [[device localizedName] UTF8String]);

        NSError *error = nil;
        AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice:device error:&error];
        if (!input) {
            printf("Input creation failed: %s\n", [[error localizedDescription] UTF8String]);
            return 1;
        }

        AVCaptureSession *session = [[AVCaptureSession alloc] init];
        [session addInput:input];

        // Add video data output
        AVCaptureVideoDataOutput *videoOutput = [[AVCaptureVideoDataOutput alloc] init];
        videoOutput.alwaysDiscardsLateVideoFrames = YES;

        FrameCapture *delegate = [[FrameCapture alloc] init];
        dispatch_queue_t queue = dispatch_queue_create("camera.capture", NULL);
        [videoOutput setSampleBufferDelegate:delegate queue:queue];

        if ([session canAddOutput:videoOutput]) {
            [session addOutput:videoOutput];
            printf("Video output added\n");
        } else {
            printf("Cannot add video output\n");
            return 1;
        }

        printf("Starting capture session...\n");
        [session startRunning];

        if (![session isRunning]) {
            printf("Session failed to start\n");
            return 1;
        }

        printf("Session running: YES\n");
        printf("Waiting for frames (3 seconds)...\n\n");

        // Wait for frames
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 3.0, false);

        printf("\nTotal frames received: %d\n", delegate.frameCount);
        printf("Got valid frame: %s\n", delegate.gotFrame ? "YES" : "NO");
        if (delegate.gotFrame) {
            printf("Frame dimensions: %dx%d\n", delegate.width, delegate.height);
            printf("Has non-zero pixel data: %s\n", delegate.hasNonZeroData ? "YES" : "NO");
            if (delegate.hasNonZeroData) {
                printf("\n*** CRITICAL: CAMERA FRAMES CAPTURED WITHOUT TCC ***\n");
            }
        }

        [session stopRunning];
        printf("\nSession stopped.\n");
    }
    return 0;
}
