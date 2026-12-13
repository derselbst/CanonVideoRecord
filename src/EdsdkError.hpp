#pragma once

#include <EDSDK.h>

#include <cstdio>
#include <stdexcept>
#include <string>

namespace canonrec {

// Returns the symbolic name of a known EDSDK error code, or nullptr if unknown.
inline const char* edsErrorName(EdsError err) {
    switch (err) {
        case EDS_ERR_OK: return "EDS_ERR_OK";

        // Generic
        case EDS_ERR_UNIMPLEMENTED: return "EDS_ERR_UNIMPLEMENTED";
        case EDS_ERR_INTERNAL_ERROR: return "EDS_ERR_INTERNAL_ERROR";
        case EDS_ERR_MEM_ALLOC_FAILED: return "EDS_ERR_MEM_ALLOC_FAILED";
        case EDS_ERR_MEM_FREE_FAILED: return "EDS_ERR_MEM_FREE_FAILED";
        case EDS_ERR_OPERATION_CANCELLED: return "EDS_ERR_OPERATION_CANCELLED";
        case EDS_ERR_INCOMPATIBLE_VERSION: return "EDS_ERR_INCOMPATIBLE_VERSION";
        case EDS_ERR_NOT_SUPPORTED: return "EDS_ERR_NOT_SUPPORTED";
        case EDS_ERR_UNEXPECTED_EXCEPTION: return "EDS_ERR_UNEXPECTED_EXCEPTION";
        case EDS_ERR_PROTECTION_VIOLATION: return "EDS_ERR_PROTECTION_VIOLATION";
        case EDS_ERR_MISSING_SUBCOMPONENT: return "EDS_ERR_MISSING_SUBCOMPONENT";
        case EDS_ERR_SELECTION_UNAVAILABLE: return "EDS_ERR_SELECTION_UNAVAILABLE";

        // File
        case EDS_ERR_FILE_IO_ERROR: return "EDS_ERR_FILE_IO_ERROR";
        case EDS_ERR_FILE_NOT_FOUND: return "EDS_ERR_FILE_NOT_FOUND";
        case EDS_ERR_FILE_PERMISSION_ERROR: return "EDS_ERR_FILE_PERMISSION_ERROR";
        case EDS_ERR_FILE_DISK_FULL_ERROR: return "EDS_ERR_FILE_DISK_FULL_ERROR";
        case EDS_ERR_FILE_ALREADY_EXISTS: return "EDS_ERR_FILE_ALREADY_EXISTS";

        // Directory
        case EDS_ERR_DIR_NOT_FOUND: return "EDS_ERR_DIR_NOT_FOUND";
        case EDS_ERR_DIR_IO_ERROR: return "EDS_ERR_DIR_IO_ERROR";

        // Property
        case EDS_ERR_PROPERTIES_UNAVAILABLE: return "EDS_ERR_PROPERTIES_UNAVAILABLE";
        case EDS_ERR_PROPERTIES_MISMATCH: return "EDS_ERR_PROPERTIES_MISMATCH";
        case EDS_ERR_PROPERTIES_NOT_LOADED: return "EDS_ERR_PROPERTIES_NOT_LOADED";

        // Parameter
        case EDS_ERR_INVALID_PARAMETER: return "EDS_ERR_INVALID_PARAMETER";
        case EDS_ERR_INVALID_HANDLE: return "EDS_ERR_INVALID_HANDLE";
        case EDS_ERR_INVALID_POINTER: return "EDS_ERR_INVALID_POINTER";
        case EDS_ERR_INVALID_INDEX: return "EDS_ERR_INVALID_INDEX";
        case EDS_ERR_INVALID_LENGTH: return "EDS_ERR_INVALID_LENGTH";
        case EDS_ERR_INVALID_FN_POINTER: return "EDS_ERR_INVALID_FN_POINTER";

        // Device
        case EDS_ERR_DEVICE_NOT_FOUND: return "EDS_ERR_DEVICE_NOT_FOUND";
        case EDS_ERR_DEVICE_BUSY: return "EDS_ERR_DEVICE_BUSY";
        case EDS_ERR_DEVICE_INVALID: return "EDS_ERR_DEVICE_INVALID";
        case EDS_ERR_DEVICE_EMERGENCY: return "EDS_ERR_DEVICE_EMERGENCY";
        case EDS_ERR_DEVICE_MEMORY_FULL: return "EDS_ERR_DEVICE_MEMORY_FULL";
        case EDS_ERR_DEVICE_INTERNAL_ERROR: return "EDS_ERR_DEVICE_INTERNAL_ERROR";
        case EDS_ERR_DEVICE_INVALID_PARAMETER: return "EDS_ERR_DEVICE_INVALID_PARAMETER";
        case EDS_ERR_DEVICE_NO_DISK: return "EDS_ERR_DEVICE_NO_DISK";
        case EDS_ERR_DEVICE_DISK_ERROR: return "EDS_ERR_DEVICE_DISK_ERROR";
        case EDS_ERR_DEVICE_CF_GATE_CHANGED: return "EDS_ERR_DEVICE_CF_GATE_CHANGED";
        case EDS_ERR_DEVICE_DIAL_CHANGED: return "EDS_ERR_DEVICE_DIAL_CHANGED";
        case EDS_ERR_DEVICE_NOT_INSTALLED: return "EDS_ERR_DEVICE_NOT_INSTALLED";
        case EDS_ERR_DEVICE_STAY_AWAKE: return "EDS_ERR_DEVICE_STAY_AWAKE";
        case EDS_ERR_DEVICE_NOT_RELEASED: return "EDS_ERR_DEVICE_NOT_RELEASED";

        // Communication
        case EDS_ERR_COMM_PORT_IS_IN_USE: return "EDS_ERR_COMM_PORT_IS_IN_USE";
        case EDS_ERR_COMM_DISCONNECTED: return "EDS_ERR_COMM_DISCONNECTED";
        case EDS_ERR_COMM_DEVICE_INCOMPATIBLE: return "EDS_ERR_COMM_DEVICE_INCOMPATIBLE";
        case EDS_ERR_COMM_BUFFER_FULL: return "EDS_ERR_COMM_BUFFER_FULL";
        case EDS_ERR_COMM_USB_BUS_ERR: return "EDS_ERR_COMM_USB_BUS_ERR";

        // Lock / Unlock
        case EDS_ERR_USB_DEVICE_LOCK_ERROR: return "EDS_ERR_USB_DEVICE_LOCK_ERROR";
        case EDS_ERR_USB_DEVICE_UNLOCK_ERROR: return "EDS_ERR_USB_DEVICE_UNLOCK_ERROR";

        // Misc / PTP
        case EDS_ERR_INVALID_FN_CALL: return "EDS_ERR_INVALID_FN_CALL";
        case EDS_ERR_WAIT_TIMEOUT_ERROR: return "EDS_ERR_WAIT_TIMEOUT_ERROR";
        case EDS_ERR_SESSION_NOT_OPEN: return "EDS_ERR_SESSION_NOT_OPEN";
        case EDS_ERR_SESSION_ALREADY_OPEN: return "EDS_ERR_SESSION_ALREADY_OPEN";
        case EDS_ERR_DEVICEPROP_NOT_SUPPORTED: return "EDS_ERR_DEVICEPROP_NOT_SUPPORTED";
        case EDS_ERR_INVALID_DEVICEPROP_VALUE: return "EDS_ERR_INVALID_DEVICEPROP_VALUE";
        case EDS_ERR_CAPTURE_ALREADY_TERMINATED: return "EDS_ERR_CAPTURE_ALREADY_TERMINATED";
        case EDS_ERR_PTP_DEVICE_BUSY: return "EDS_ERR_PTP_DEVICE_BUSY";
        case EDS_ERR_OPERATION_REFUSED: return "EDS_ERR_OPERATION_REFUSED";
        case EDS_ERR_LENS_COVER_CLOSE: return "EDS_ERR_LENS_COVER_CLOSE";
        case EDS_ERR_LOW_BATTERY: return "EDS_ERR_LOW_BATTERY";
        case EDS_ERR_OBJECT_NOTREADY: return "EDS_ERR_OBJECT_NOTREADY";
        case EDS_ERR_MEMORYSTATUS_NOTREADY: return "EDS_ERR_MEMORYSTATUS_NOTREADY";

        // Take picture
        case EDS_ERR_TAKE_PICTURE_NO_CARD_NG: return "EDS_ERR_TAKE_PICTURE_NO_CARD_NG";
        case EDS_ERR_TAKE_PICTURE_CARD_NG: return "EDS_ERR_TAKE_PICTURE_CARD_NG";
        case EDS_ERR_TAKE_PICTURE_CARD_PROTECT_NG: return "EDS_ERR_TAKE_PICTURE_CARD_PROTECT_NG";

        default: return nullptr;
    }
}

// Formats an error code as "EDS_ERR_NAME (0x........)" (or just the hex value
// when the code is not known).
inline std::string edsErrorToString(EdsError err) {
    char hex[16];
    std::snprintf(hex, sizeof(hex), "0x%08lX", static_cast<unsigned long>(err));
    const char* name = edsErrorName(err);
    if (name != nullptr) {
        return std::string(name) + " (" + hex + ")";
    }
    return std::string("Unknown EDSDK error (") + hex + ")";
}

// Exception carrying a human-readable message and (optionally) the originating
// EDSDK error code.
class EdsdkException : public std::runtime_error {
public:
    explicit EdsdkException(const std::string& message, EdsError code = EDS_ERR_OK)
        : std::runtime_error(message), code_(code) {}

    EdsError code() const noexcept { return code_; }

private:
    EdsError code_;
};

// Throws an EdsdkException if the call did not succeed.
inline void checkEds(EdsError err, const char* context) {
    if (err != EDS_ERR_OK) {
        throw EdsdkException(std::string(context) + " failed: " + edsErrorToString(err), err);
    }
}

}  // namespace canonrec
