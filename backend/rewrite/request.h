#pragma once
// This worker never touches a hardware or game-memory session. HEN's control
// thread can always answer start/stop/session requests independently of disk IO.
static Result request(u32 command, const void *input, size_t length, void *output, size_t *size,
                      void *context) {
    DpApp *a = context;
    uint64_t program = command == DockPerfCommand_ModuleRegister ? pluginRunningApplication() : 0;
    mutexLock(&a->lock);
    if (command == DockPerfCommand_ModuleRegister) {
        a->core.hen_program = program;
        a->core.sample.time_ms = milliseconds();
    }
    DpError error = dp_dispatch(&a->core, command, input, length, output, size);
    if (error == DpOk && a->core.dirty) {
        a->persist = true;
        a->revision++;
        a->core.dirty = false;
    }
    mutexUnlock(&a->lock);
    switch (error) {
    case DpOk:
        return 0;
    case DpNotFound:
        return MAKERESULT(Module_Libnx, LibnxError_NotFound);
    case DpIo:
        return MAKERESULT(Module_Libnx, LibnxError_IoError);
    default:
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    }
}
