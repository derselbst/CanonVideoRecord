#include "CameraController.hpp"

#include "EdsdkError.hpp"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>

namespace canonrec {
namespace {

using namespace std::chrono_literals;

// Below this amount of free space the card is treated as effectively full: a
// meaningful movie clip cannot be recorded into so little room.
constexpr EdsUInt64 kMinFreeSpaceBytes = 100ull * 1024 * 1024;  // 100 MiB

// kEdsPropID_Record values (see EDSDK reference 5.2.73).
constexpr EdsUInt32 kRecordBegin = 4;
constexpr EdsUInt32 kRecordEnd = 0;

constexpr EdsUInt32 kRecordStatusUnknown = 0xFFFFFFFF;

std::string toHex(EdsUInt32 value) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "0x%08lX", static_cast<unsigned long>(value));
    return buffer;
}

// Maps a kEdsStateEvent_CaptureError parameter (see reference 4.2.17) to a
// human-readable message.
std::string describeCaptureError(EdsUInt32 code) {
    switch (code) {
        case 0x00000001: return "the camera reported a shooting failure.";
        case 0x00000002: return "the lens was closed.";
        case 0x00000003: return "the camera reported a general shooting-mode error.";
        case 0x00000004: return "the sensor is being cleaned.";
        case 0x00000005: return "the camera is set for silent operation.";
        case 0x00000006: return "no memory card is inserted in the camera.";
        case 0x00000007: return "the memory card is full or a card error occurred.";
        case 0x00000008: return "the memory card is write-protected.";
        default: return "the camera reported capture error code " + toHex(code) + ".";
    }
}

}  // namespace

CameraController::~CameraController() {
    if (recording_ && camera_ != nullptr) {
        EdsUInt32 stop = kRecordEnd;
        EdsSetPropertyData(camera_, kEdsPropID_Record, 0, sizeof(stop), &stop);
        recording_ = false;
        processEvents(1000ms);  // give the camera time to finalize the last file
    }
    if (sessionOpen_ && camera_ != nullptr) {
        EdsCloseSession(camera_);
        sessionOpen_ = false;
    }
    if (camera_ != nullptr) {
        EdsRelease(camera_);
        camera_ = nullptr;
    }
    if (sdkInitialized_) {
        EdsTerminateSDK();
        sdkInitialized_ = false;
    }
}

void CameraController::initialize() {
    checkEds(EdsInitializeSDK(), "EdsInitializeSDK");
    sdkInitialized_ = true;
}

void CameraController::connectFirstCamera() {
    EdsCameraListRef cameraList = nullptr;
    checkEds(EdsGetCameraList(&cameraList), "EdsGetCameraList");

    EdsUInt32 count = 0;
    EdsError err = EdsGetChildCount(cameraList, &count);
    if (err != EDS_ERR_OK) {
        EdsRelease(cameraList);
        checkEds(err, "EdsGetChildCount");
    }
    if (count == 0) {
        EdsRelease(cameraList);
        throw EdsdkException(
            "No Canon camera was found. Connect the camera via USB, switch it on, "
            "and make sure no other software (EOS Utility, etc.) is using it.",
            EDS_ERR_DEVICE_NOT_FOUND);
    }

    err = EdsGetChildAtIndex(cameraList, 0, &camera_);
    EdsRelease(cameraList);
    checkEds(err, "EdsGetChildAtIndex");

    // Register handlers before opening the session so no early event is missed.
    checkEds(EdsSetObjectEventHandler(camera_, kEdsObjectEvent_All,
                                      &CameraController::onObjectEventThunk, this),
             "EdsSetObjectEventHandler");
    checkEds(EdsSetPropertyEventHandler(camera_, kEdsPropertyEvent_All,
                                        &CameraController::onPropertyEventThunk, this),
             "EdsSetPropertyEventHandler");
    checkEds(EdsSetCameraStateEventHandler(camera_, kEdsStateEvent_All,
                                           &CameraController::onStateEventThunk, this),
             "EdsSetCameraStateEventHandler");

    checkEds(EdsOpenSession(camera_), "EdsOpenSession");
    sessionOpen_ = true;
    processEvents(300ms);  // let initial property notifications drain
}

void CameraController::prepareForMovie() {
    // Movies can only be recorded when the camera itself is the storage target.
    EdsUInt32 saveTo = kEdsSaveTo_Camera;
    checkEds(EdsSetPropertyData(camera_, kEdsPropID_SaveTo, 0, sizeof(saveTo), &saveTo),
             "Setting save destination to the camera card");
    processEvents(200ms);
}

void CameraController::runRecordingLoop(std::chrono::seconds segmentLength,
                                        const std::atomic<bool>& cancelled) {
    unsigned long segment = 0;

    while (!cancelled.load()) {
        ensureSpaceAvailable();

        ++segment;
        std::cout << "[segment " << segment << "] starting movie recording..." << std::endl;
        startRecording();

        const auto segmentStart = std::chrono::steady_clock::now();
        auto lastReport = segmentStart;

        while (!cancelled.load() && !captureErrorOccurred_.load() &&
               !stoppedByCamera_.load() && !internalError_.load() &&
               !cameraDisconnected_.load()) {
            if (std::chrono::steady_clock::now() - segmentStart >= segmentLength) {
                break;
            }

            EdsGetEvent();
            std::this_thread::sleep_for(50ms);

            const auto now = std::chrono::steady_clock::now();
            if (now - lastReport >= 60s) {
                lastReport = now;
                const auto elapsed =
                    std::chrono::duration_cast<std::chrono::seconds>(now - segmentStart).count();
                std::cout << "[segment " << segment << "] recording... "
                          << (elapsed / 60) << " min " << (elapsed % 60) << " s elapsed"
                          << std::endl;
            }
        }

        stopRecording();
        processEvents(1500ms);  // allow the camera to close and write the clip file

        // A user-requested cancel wins over any pending failure: stop cleanly.
        if (cancelled.load()) {
            break;
        }
        throwIfFailure();

        std::cout << "[segment " << segment << "] segment complete; re-triggering..."
                  << std::endl;
    }

    std::cout << "Cancellation requested - recording stopped." << std::endl;
}

void CameraController::startRecording() {
    clearFailureFlags();
    requestedStop_.store(false);

    EdsUInt32 begin = kRecordBegin;
    EdsError err = EDS_ERR_OK;
    for (int attempt = 0; attempt < 10; ++attempt) {
        err = EdsSetPropertyData(camera_, kEdsPropID_Record, 0, sizeof(begin), &begin);
        if (err != EDS_ERR_DEVICE_BUSY && err != EDS_ERR_PTP_DEVICE_BUSY) {
            break;
        }
        processEvents(500ms);  // camera busy right after connect/stop; back off
    }

    if (err != EDS_ERR_OK) {
        requestedStop_.store(true);
        if (err == EDS_ERR_DEVICE_MEMORY_FULL || err == EDS_ERR_FILE_DISK_FULL_ERROR) {
            throw EdsdkException(
                "Could not start recording: the camera memory card is full.", err);
        }
        if (err == EDS_ERR_DEVICE_NO_DISK) {
            throw EdsdkException(
                "Could not start recording: no memory card is inserted in the camera.", err);
        }
        throw EdsdkException(
            "Could not start movie recording (" + edsErrorToString(err) +
                "). Make sure the camera is switched to movie mode.",
            err);
    }

    recording_ = true;

    // Confirm the camera actually entered recording. If the property reads back
    // as "stopped" the start silently failed - usually a full card or the camera
    // is not in movie mode.
    processEvents(700ms);
    const EdsUInt32 status = readRecordStatus();
    if (status == kRecordEnd) {
        recording_ = false;
        requestedStop_.store(true);

        bool hasWritableVolume = false;
        const EdsUInt64 freeBytes = totalFreeSpaceBytes(hasWritableVolume);
        if (!hasWritableVolume) {
            throw EdsdkException(
                "Recording did not start: no writable memory card detected in the camera.",
                EDS_ERR_DEVICE_NO_DISK);
        }
        if (freeBytes < kMinFreeSpaceBytes) {
            throw EdsdkException(
                "Recording did not start: the camera memory card is full.",
                EDS_ERR_DEVICE_MEMORY_FULL);
        }
        throw EdsdkException(
            "Recording did not start. Make sure the camera is switched to movie mode "
            "and set to manual exposure.");
    }
}

void CameraController::stopRecording() {
    if (!recording_) {
        return;
    }
    requestedStop_.store(true);
    EdsUInt32 end = kRecordEnd;
    EdsError err = EdsSetPropertyData(camera_, kEdsPropID_Record, 0, sizeof(end), &end);
    recording_ = false;
    if (err != EDS_ERR_OK) {
        // The camera may already have stopped on its own; treat as non-fatal.
        std::cerr << "Warning: stopping recording returned " << edsErrorToString(err)
                  << std::endl;
    }
}

EdsUInt32 CameraController::readRecordStatus() {
    EdsUInt32 value = kRecordStatusUnknown;
    EdsError err = EdsGetPropertyData(camera_, kEdsPropID_Record, 0, sizeof(value), &value);
    if (err != EDS_ERR_OK) {
        return kRecordStatusUnknown;  // don't treat an unreadable status as failure
    }
    return value;
}

void CameraController::ensureSpaceAvailable() {
    bool hasWritableVolume = false;
    const EdsUInt64 freeBytes = totalFreeSpaceBytes(hasWritableVolume);

    if (!hasWritableVolume) {
        throw EdsdkException(
            "No writable memory card detected in the camera. Insert a card and make "
            "sure it is not write-protected.",
            EDS_ERR_DEVICE_NO_DISK);
    }
    if (freeBytes < kMinFreeSpaceBytes) {
        throw EdsdkException(
            "The camera memory card is full - cannot start another recording.",
            EDS_ERR_DEVICE_MEMORY_FULL);
    }
}

EdsUInt64 CameraController::totalFreeSpaceBytes(bool& hasWritableVolume) {
    hasWritableVolume = false;
    EdsUInt64 total = 0;

    EdsUInt32 count = 0;
    if (EdsGetChildCount(camera_, &count) != EDS_ERR_OK) {
        return 0;
    }

    for (EdsUInt32 i = 0; i < count; ++i) {
        EdsVolumeRef volume = nullptr;
        if (EdsGetChildAtIndex(camera_, static_cast<EdsInt32>(i), &volume) != EDS_ERR_OK) {
            continue;
        }

        EdsVolumeInfo info{};
        if (EdsGetVolumeInfo(volume, &info) == EDS_ERR_OK) {
            const bool present = info.storageType != kEdsStorageType_Non;
            const bool writable =
                info.access == kEdsAccess_Write || info.access == kEdsAccess_ReadWrite;
            if (present && writable) {
                hasWritableVolume = true;
                total += info.freeSpaceInBytes;
            }
        }
        EdsRelease(volume);
    }

    return total;
}

void CameraController::throwIfFailure() {
    if (cameraDisconnected_.load()) {
        throw EdsdkException(
            "The camera was disconnected (USB cable unplugged or camera powered off).",
            EDS_ERR_COMM_DISCONNECTED);
    }
    if (internalError_.load()) {
        throw EdsdkException(
            "The camera reported an internal SDK error; the connection is no longer reliable.",
            EDS_ERR_INTERNAL_ERROR);
    }
    if (captureErrorOccurred_.load()) {
        const EdsUInt32 code = captureErrorCode_.load();
        throw EdsdkException("Recording failed: " + describeCaptureError(code));
    }
    if (stoppedByCamera_.load()) {
        bool hasWritableVolume = false;
        const EdsUInt64 freeBytes = totalFreeSpaceBytes(hasWritableVolume);
        if (!hasWritableVolume) {
            throw EdsdkException(
                "Recording stopped: the memory card is no longer accessible.",
                EDS_ERR_DEVICE_NO_DISK);
        }
        if (freeBytes < kMinFreeSpaceBytes) {
            throw EdsdkException(
                "Recording stopped: the camera memory card is full.",
                EDS_ERR_DEVICE_MEMORY_FULL);
        }
        throw EdsdkException(
            "Movie recording stopped unexpectedly (possible overheating or a camera-side "
            "condition).");
    }
}

void CameraController::processEvents(std::chrono::milliseconds duration) {
    const auto deadline = std::chrono::steady_clock::now() + duration;
    do {
        EdsGetEvent();
        std::this_thread::sleep_for(50ms);
    } while (std::chrono::steady_clock::now() < deadline);
}

void CameraController::clearFailureFlags() {
    stoppedByCamera_.store(false);
    captureErrorOccurred_.store(false);
    captureErrorCode_.store(0);
    internalError_.store(false);
    // cameraDisconnected_ is intentionally sticky: a disconnect is permanent.
}

// --- Event callbacks ---------------------------------------------------------

EdsError EDSCALLBACK CameraController::onStateEventThunk(EdsStateEvent event,
                                                        EdsUInt32 param,
                                                        EdsVoid* context) {
    if (context != nullptr) {
        static_cast<CameraController*>(context)->onStateEvent(event, param);
    }
    return EDS_ERR_OK;
}

EdsError EDSCALLBACK CameraController::onObjectEventThunk(EdsObjectEvent event,
                                                         EdsBaseRef ref,
                                                         EdsVoid* context) {
    if (context != nullptr) {
        static_cast<CameraController*>(context)->onObjectEvent(event, ref);
    } else if (ref != nullptr) {
        EdsRelease(ref);
    }
    return EDS_ERR_OK;
}

EdsError EDSCALLBACK CameraController::onPropertyEventThunk(EdsPropertyEvent /*event*/,
                                                           EdsPropertyID property,
                                                           EdsUInt32 /*param*/,
                                                           EdsVoid* context) {
    if (context != nullptr) {
        static_cast<CameraController*>(context)->onPropertyEvent(property);
    }
    return EDS_ERR_OK;
}

void CameraController::onStateEvent(EdsStateEvent event, EdsUInt32 param) {
    switch (event) {
        case kEdsStateEvent_CaptureError:
            captureErrorCode_.store(param);
            captureErrorOccurred_.store(true);
            break;
        case kEdsStateEvent_InternalError:
            internalError_.store(true);
            break;
        case kEdsStateEvent_Shutdown:
            cameraDisconnected_.store(true);
            break;
        default:
            break;
    }
}

void CameraController::onObjectEvent(EdsObjectEvent event, EdsBaseRef ref) {
    switch (event) {
        case kEdsObjectEvent_DirItemCreated:
            if (ref != nullptr) {
                EdsDirectoryItemInfo info{};
                if (EdsGetDirectoryItemInfo(ref, &info) == EDS_ERR_OK && !info.isFolder) {
                    std::cout << "  saved on card: " << info.szFileName << std::endl;
                }
            }
            break;
        case kEdsObjectEvent_DirItemRequestTransfer:
            // We keep every clip on the card, so decline transfer requests.
            if (ref != nullptr) {
                EdsDownloadCancel(ref);
            }
            break;
        default:
            break;
    }

    if (ref != nullptr) {
        EdsRelease(ref);
    }
}

void CameraController::onPropertyEvent(EdsPropertyID property) {
    if (property != kEdsPropID_Record) {
        return;
    }
    // The camera stopped recording without us asking -> auto clip limit reached,
    // card full, or another camera-side condition.
    if (!requestedStop_.load() && readRecordStatus() == kRecordEnd) {
        stoppedByCamera_.store(true);
    }
}

}  // namespace canonrec
