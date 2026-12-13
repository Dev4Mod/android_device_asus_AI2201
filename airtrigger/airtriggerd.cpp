/*
 * SPDX-FileCopyrightText: 2026 Dev4Mod
 * SPDX-License-Identifier: Apache-2.0
 *
 * Bridges the ROG Phone 6 AirTriggers (Sentons SNT8100 grip sensor) to regular key events.
 *
 * The grip driver reports tap gestures through an input device that encodes the gesture in
 * ABS_MT_* axes, which Android does not understand. This daemon enables tap detection on both
 * triggers, decodes those reports and re-emits them as KEY_F13 (left trigger) and KEY_F14 (right
 * trigger) from a uinput device, so they can be mapped to screen taps (e.g. by the Game Space key
 * mapper). Tap detection is turned off again when the daemon stops.
 *
 * F13/F14 are used because the framework keeps the MACRO keys for itself and never delivers them
 * to apps, while gamepad buttons would make games believe a controller is connected.
 */

#define LOG_TAG "airtriggerd"

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <string>

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/unique_fd.h>

using android::base::unique_fd;
using android::base::WriteStringToFile;

namespace {

constexpr const char* kGripDeviceName = "snt8100fsr";
constexpr const char* kTapEnableNode = "/proc/driver/grip_tap_en";
constexpr const char* kUinputDeviceName = "AirTrigger";

// Tap gestures are reported with ABS_MT_TOOL_X = tap id + 1 and ABS_MT_TRACKING_ID = 0 on touch
// down and 1 on release. Tap id 0 is the left trigger and tap id 1 the right one (landscape,
// camera on the left).
constexpr int kTapCount = 2;
constexpr int kTapKeys[kTapCount] = {KEY_F13, KEY_F14};
constexpr int kTrackingDown = 0;
constexpr int kTrackingUp = 1;

volatile sig_atomic_t gStop = 0;

void onSignal(int) {
    gStop = 1;
}

void setTapDetection(bool enable) {
    for (int id = 0; id < kTapCount; id++) {
        // The driver expects "<tap id> <value>".
        std::string cmd = std::to_string(id) + " " + (enable ? "1" : "0");
        if (!WriteStringToFile(cmd, kTapEnableNode)) {
            PLOG(ERROR) << "Failed to write '" << cmd << "' to " << kTapEnableNode;
        }
    }
}

unique_fd openGripDevice() {
    std::unique_ptr<DIR, decltype(&closedir)> dir(opendir("/dev/input"), closedir);
    if (!dir) {
        PLOG(ERROR) << "Failed to open /dev/input";
        return {};
    }
    while (struct dirent* entry = readdir(dir.get())) {
        if (strncmp(entry->d_name, "event", 5) != 0) continue;
        std::string path = std::string("/dev/input/") + entry->d_name;
        unique_fd fd(open(path.c_str(), O_RDONLY | O_CLOEXEC));
        if (fd < 0) continue;
        char name[64] = {};
        if (ioctl(fd.get(), EVIOCGNAME(sizeof(name) - 1), name) < 0) continue;
        if (strcmp(name, kGripDeviceName) == 0) {
            LOG(INFO) << "Using grip sensor at " << path;
            return fd;
        }
    }
    LOG(ERROR) << "Grip sensor input device not found";
    return {};
}

unique_fd createUinputDevice() {
    unique_fd fd(open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC));
    if (fd < 0) {
        PLOG(ERROR) << "Failed to open /dev/uinput";
        return {};
    }
    ioctl(fd.get(), UI_SET_EVBIT, EV_KEY);
    for (int key : kTapKeys) {
        ioctl(fd.get(), UI_SET_KEYBIT, key);
    }

    struct uinput_setup setup = {};
    strncpy(setup.name, kUinputDeviceName, UINPUT_MAX_NAME_SIZE - 1);
    setup.id.bustype = BUS_VIRTUAL;
    setup.id.vendor = 0x0b05;  // ASUSTeK
    setup.id.product = 0x0001;
    if (ioctl(fd.get(), UI_DEV_SETUP, &setup) < 0 || ioctl(fd.get(), UI_DEV_CREATE) < 0) {
        PLOG(ERROR) << "Failed to create uinput device";
        return {};
    }
    return fd;
}

void emit(int fd, int type, int code, int value) {
    struct input_event ev = {};
    ev.type = type;
    ev.code = code;
    ev.value = value;
    if (write(fd, &ev, sizeof(ev)) != sizeof(ev)) {
        PLOG(WARNING) << "Failed to write input event";
    }
}

void sendKey(int fd, int key, bool down) {
    emit(fd, EV_KEY, key, down ? 1 : 0);
    emit(fd, EV_SYN, SYN_REPORT, 0);
}

}  // namespace

int main() {
    struct sigaction sa = {};
    sa.sa_handler = onSignal;
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);

    unique_fd grip = openGripDevice();
    if (grip < 0) return 1;
    unique_fd uinput = createUinputDevice();
    if (uinput < 0) return 1;

    setTapDetection(true);

    bool pressed[kTapCount] = {};
    int gesture = 0;
    int tracking = -1;

    struct pollfd pfd = {.fd = grip.get(), .events = POLLIN};
    while (!gStop) {
        int ret = poll(&pfd, 1, -1);
        if (ret < 0) {
            if (errno == EINTR) continue;
            PLOG(ERROR) << "poll failed";
            break;
        }

        struct input_event events[32];
        ssize_t n = read(grip.get(), events, sizeof(events));
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) continue;
            PLOG(ERROR) << "read failed";
            break;
        }

        for (size_t i = 0; i < n / sizeof(struct input_event); i++) {
            const struct input_event& ev = events[i];
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_MT_TOOL_X) gesture = ev.value;
                else if (ev.code == ABS_MT_TRACKING_ID) tracking = ev.value;
            } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
                int id = gesture - 1;
                if (id >= 0 && id < kTapCount &&
                    (tracking == kTrackingDown || tracking == kTrackingUp)) {
                    bool down = tracking == kTrackingDown;
                    if (pressed[id] != down) {
                        pressed[id] = down;
                        sendKey(uinput.get(), kTapKeys[id], down);
                    }
                }
            }
        }
    }

    for (int id = 0; id < kTapCount; id++) {
        if (pressed[id]) sendKey(uinput.get(), kTapKeys[id], false);
    }
    setTapDetection(false);
    ioctl(uinput.get(), UI_DEV_DESTROY);
    LOG(INFO) << "Stopped";
    return 0;
}
