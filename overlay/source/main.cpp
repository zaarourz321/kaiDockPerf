#define TESLA_INIT_IMPL
#include "build_lookup.h"
#include "profile.hpp"
#include "skin.hpp"
#include <cstdio>
#include <cstring>
#include <dockperf/ipc.h>
#include <exception_wrap.hpp>
#include <tesla.hpp>
#include "clock_ui.hpp"

namespace {
struct CatalogEntry {
    uint64_t id;
    const char *name;
    bool edition;
};
constexpr CatalogEntry catalog[] = {
#include "combined.inc"
};
class Controls final : public tsl::Gui {
    Service service{};
    DockPerfStatus current{};
    DockPerfGlobal global{};
    dp::Editor editor{};
    Item *mode{}, *battery{}, *notify{}, *save{}, *enabled{}, *power{}, *temperature{}, *delivery{},
        *clocks[3]{};
    bool online = false;
    u64 last = 0;
    std::string title = "DockPerf", state = "Connecting", message = "Waiting for backend";
    static u64 now() { return armTicksToNs(armGetSystemTick()) / 1000000; }
    void disconnect() {
        if (serviceIsActive(&service))
            serviceClose(&service);
        service = {};
        online = false;
        loaded = false;
    }
    void failure(const char *where, Result rc) {
        char text[96];
        std::snprintf(text, sizeof text, "%s: %08X", where, unsigned(rc));
        message = text;
        state = "Reconnecting";
        disconnect();
    }
    bool readProfile(DockPerfKey key, DockPerfProfile &profile) {
        profile = {};
        Result rc = serviceDispatchInOut(&service, DockPerfCommand_GetProfile, key, profile);
        if (rc == MAKERESULT(Module_Libnx, LibnxError_NotFound) && key.kind) {
            profile.key = key;
            return true;
        }
        if (R_FAILED(rc)) {
            failure("Read settings", rc);
            return false;
        }
        return true;
    }
    DockPerfKey scope(const DockPerfStatus &s) {
        const uint8_t zero[16]{};
        if (!s.program_id)
            return {};
        return dp::key(s, std::memcmp(s.build_id, zero, 16) != 0);
    }
    bool loadProfiles() {
        if (!readProfile({}, editor.base))
            return false;
        DockPerfKey key = scope(current);
        editor.program = {};
        if (key.kind == DockPerfKey_Build && !readProfile(dp::key(current, false), editor.program))
            return false;
        if (!readProfile(key, editor.saved))
            return false;
        editor.draft = editor.saved;
        return true;
    }
    void render() {
        mode->setValue(editor.display(0));
        battery->setValue(editor.display(5));
        notify->setValue(editor.display(1));
        enabled->setValue(global.enabled ? "On" : "Off");
        delivery->setValue(online ? dp::delivery(current) : "Disconnected");
        save->setValue(!online          ? "Unavailable"
                       : editor.dirty() ? "Save"
                       : dp::canRefresh(current) ? "Reapply"
                                        : "Saved",
                       !online || (!editor.dirty() && !dp::canRefresh(current)));
    }
    void edit(int field) {
        if (!online)
            return;
        if (!editor.draft.key.kind) {
            unsigned value = editor.value(field);
            dp::put(editor.draft, field, field == 0 ? (value + 1) % 4 : !value);
            editor.draft.set_mask = DockPerfField_All;
        } else
            editor.cycle(field);
        message = "Press Apply & save";
        render();
    }
    void saveProfile() {
        if (!online)
            return;
        if (!editor.dirty()) {
            if (!dp::canRefresh(current)) {
                message = "Reapply needs live mode and notifications";
                return;
            }
            Result rc = serviceDispatchIn(&service, DockPerfCommand_RefreshMode, editor.draft.key);
            message = R_SUCCEEDED(rc) ? "Mode requested again" : "Reapply unavailable";
            if (R_SUCCEEDED(rc)) delivery->setValue("Waiting for sync");
            last = 0;
            return;
        }
        Result rc;
        if (editor.draft.key.kind == DockPerfKey_Default) {
            DockPerfDefaults request{editor.draft, global.battery_min_pct};
            rc = serviceDispatchIn(&service, DockPerfCommand_SaveDefaults, request);
        } else if (editor.draft.set_mask)
            rc = serviceDispatchIn(&service, DockPerfCommand_SetProfile, editor.draft);
        else
            rc = serviceDispatchIn(&service, DockPerfCommand_DeleteProfile, editor.draft.key);
        if (R_FAILED(rc)) {
            failure("Save settings", rc);
            return;
        }
        DockPerfProfile verified{};
        if (!readProfile(editor.draft.key, verified))
            return;
        if (!dp::equal(verified, editor.draft)) {
            message = "Save verification failed";
            return;
        }
        editor.saved = verified;
        editor.draft = verified;
        message = "Saved profile";
        last = 0;
        render();
        if (current.flags & DockPerfStatus_Sync) delivery->setValue("Waiting for sync");
    }
    void toggleEnabled() {
        if (!online)
            return;
        DockPerfGlobal next = global;
        next.enabled = !next.enabled;
        Result rc = serviceDispatchIn(&service, DockPerfCommand_SetGlobal, next);
        if (R_FAILED(rc)) {
            failure("Change mode control", rc);
            return;
        }
        global = next;
        last = 0;
        message = next.enabled ? "Mode control enabled" : "Mode control off; monitoring active";
        render();
    }
    void refresh() {
        if (!online) {
            uint32_t version;
            Result rc = dockperfConnect(&service, &version);
            if (R_FAILED(rc)) {
                if (rc == MAKERESULT(Module_Libnx, LibnxError_IncompatSysVer)) {
                    message = "Update DockPerf NSO and reload kaiHEN";
                    state = "Backend mismatch";
                    disconnect();
                } else failure("Connect", rc);
                return;
            }
            online = true;
            message = "Connected";
            current = {};
        }
        DockPerfFocusStatus reply{};
        DockPerfGlobal g{};
        Result rc = serviceDispatchOut(&service, DockPerfCommand_GetFocusStatus, reply);
        if (R_SUCCEEDED(rc))
            rc = serviceDispatchOut(&service, DockPerfCommand_GetGlobal, g);
        if (R_FAILED(rc)) {
            failure("Read status", rc);
            return;
        }
        DockPerfKey previous = scope(current), next = scope(reply.status);
        bool changed = std::memcmp(&previous, &next, sizeof(next)) != 0;
        current = reply.status;
        global = g;
        if (changed || !loaded) {
            loaded = loadProfiles();
            if (!loaded)
                return;
        } else if (!editor.dirty()) {
            if (!loadProfiles())
                return;
        }
        title = current.program_id ? "Current game" : "Default profile";
        for (uint64_t id : {catalog_build_title(current.build_id), current.program_id,
                            catalog_nx_base(current.program_id)}) {
            if (!id)
                continue;
            bool found = false;
            for (const auto &entry : catalog)
                if (entry.id == id) {
                    title = entry.name;
                    found = true;
                    break;
                }
            if (found)
                break;
        }
        state =
            !global.enabled                            ? "Mode control off"
            : !current.program_id                      ? "No game running"
            : !(current.flags & DockPerfStatus_Module) ? "Module not attached"
            : (current.flags & DockPerfStatus_StartSystem) && !(current.flags & DockPerfStatus_Live)
                ? "Relaunch game"
                : dp::holdReason(current);
        if (changed)
            message = "Profile selected automatically";
        power->setValue(current.flags & DockPerfStatus_RealDocked  ? "In dock"
                        : current.flags & DockPerfStatus_Plugged   ? "Charger"
                        : current.flags & DockPerfStatus_Unplugged ? "Battery"
                                                                   : "Unknown");
        char value[32];
        if (current.soc_mc == INT32_MIN)
            std::snprintf(value, sizeof value, "Unknown");
        else
            std::snprintf(value, sizeof value, "%.1f C", current.soc_mc / 1000.);
        temperature->setValue(value);
        const uint32_t hz[] = {current.cpu_hz, current.gpu_hz, current.mem_hz};
        for (int i = 0; i < 3; i++) {
            rates_format(hz[i], value, sizeof value);
            clocks[i]->setValue(hz[i] ? value : "Unknown");
        }
        render();
    }
    bool loaded = false;

  public:
    ~Controls() override {
        disconnect();
    }
    tsl::elm::Element *createUI() override {
        auto *frame = new tsl::elm::OverlayFrame("DockPerf", "Overlay / 3.3.2");
        auto *list = new tsl::elm::List();
        list->addItem(new tsl::elm::CustomDrawer([this](skin::R *r, s32 x, s32 y, s32 w, s32) {
                          skin::hero(r, x, y, w, title, state);
                          r->drawString(message, false, x + 8, y + 118, 16, skin::peach, w - 16);
                      }),
                      128);
        auto add = [list](const char *name, skin::Icon icon) {
            auto *item = new Item(name, icon);
            list->addItem(item);
            return item;
        };
        auto bind = [](Item *item, std::function<void()> action) {
            item->setClickListener([action](u64 keys) {
                if (!(keys & HidNpadButton_A))
                    return false;
                action();
                return true;
            });
        };
        enabled = add("Mode control", skin::Pulse);
        bind(enabled, [this] { toggleEnabled(); });
        mode = add("Mode", skin::Pulse);
        bind(mode, [this] { edit(0); });
        battery = add("Battery boost", skin::Cell);
        bind(battery, [this] { edit(5); });
        notify = add("Notifications", skin::Alert);
        bind(notify, [this] { edit(1); });
        save = add("Apply & save", skin::Tick);
        bind(save, [this] { saveProfile(); });
        delivery = add("Live mode", skin::Pulse);
        auto *clockSettings=add("Clock selection",skin::Chip);
        bind(clockSettings,[this]{
            if(editor.dirty()){message="Apply mode settings before editing clocks";return;}
            tsl::changeTo<ClockSettings>(editor.draft.key);
        });
        list->addItem(new tsl::elm::CategoryHeader("Live status"));
        power = add("Power", skin::Cell);
        temperature = add("Temperature", skin::Pulse);
        const char *names[] = {"CPU", "GPU", "Memory"};
        for (int i = 0; i < 3; i++)
            clocks[i] = add(names[i], skin::Chip);
        frame->setContent(list);
        refresh();
        return frame;
    }
    void update() override {
        if (now() - last < 1000)
            return;
        last = now();
        refresh();
    }
};
class Overlay final : public tsl::Overlay {
    std::unique_ptr<tsl::Gui> loadInitialGui() override { return initially<Controls>(); }
};
} // namespace
int main(int argc, char **argv) { return tsl::loop<Overlay>(argc, argv); }
