#pragma once

#include <EDSDK.h>

#include <atomic>
#include <chrono>

namespace canonrec {

// Drives a single Canon EOS camera over USB: connects, configures it for movie
// recording to the in-camera memory card, and continuously re-triggers movie
// recording in fixed-length segments to work around the camera's ~29:59 clip
// limit. All EDSDK calls happen on the thread that owns the instance.
class CameraController {
public:
    CameraController() = default;
    ~CameraController();

    CameraController(const CameraController&) = delete;
    CameraController& operator=(const CameraController&) = delete;

    // Loads the EDSDK libraries. Must be called once before anything else.
    void initialize();

    // Finds the first USB-connected camera, registers event handlers and opens
    // a session. Throws EdsdkException if no camera is available.
    void connectFirstCamera();

    // Configures the camera to store recordings on its own memory card.
    void prepareForMovie();

    // Records back-to-back movie segments of at most segmentLength until
    // cancelled becomes true. Throws EdsdkException on any recording failure
    // (card full, card missing, camera disconnect, capture error, ...).
    void runRecordingLoop(std::chrono::seconds segmentLength,
                          const std::atomic<bool>& cancelled);

private:
    // EDSDK C callbacks -> forwarded to the instance carried in inContext.
    static EdsError EDSCALLBACK onStateEventThunk(EdsStateEvent event,
                                                  EdsUInt32 param,
                                                  EdsVoid* context);
    static EdsError EDSCALLBACK onObjectEventThunk(EdsObjectEvent event,
                                                   EdsBaseRef ref,
                                                   EdsVoid* context);
    static EdsError EDSCALLBACK onPropertyEventThunk(EdsPropertyEvent event,
                                                     EdsPropertyID property,
                                                     EdsUInt32 param,
                                                     EdsVoid* context);

    void onStateEvent(EdsStateEvent event, EdsUInt32 param);
    void onObjectEvent(EdsObjectEvent event, EdsBaseRef ref);
    void onPropertyEvent(EdsPropertyID property);

    void startRecording();
    void stopRecording();
    EdsUInt32 readRecordStatus();
    void ensureSpaceAvailable();
    EdsUInt64 totalFreeSpaceBytes(bool& hasWritableVolume);
    void throwIfFailure();

    // Pumps camera events for the given duration (console apps must call
    // EdsGetEvent regularly to receive callbacks).
    void processEvents(std::chrono::milliseconds duration);

    void clearFailureFlags();

    EdsCameraRef camera_ = nullptr;
    bool sdkInitialized_ = false;
    bool sessionOpen_ = false;
    bool recording_ = false;

    // Set from event callbacks; consumed on the main thread.
    std::atomic<bool> requestedStop_{true};
    std::atomic<bool> stoppedByCamera_{false};
    std::atomic<bool> captureErrorOccurred_{false};
    std::atomic<EdsUInt32> captureErrorCode_{0};
    std::atomic<bool> internalError_{false};
    std::atomic<bool> cameraDisconnected_{false};
};

}  // namespace canonrec
