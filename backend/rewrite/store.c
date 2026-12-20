#include "store.h"
#include <ctype.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void dp_history_load(DpStore *s) {
    FILE *f = fopen(DP_HISTORY, "r");
    if (!f)
        return;
    char line[192];
    DpHistoryEntry *entry = NULL;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "[build.", 7)) {
            entry = NULL;
            char *end = strchr(line + 7, ']');
            if (!end || s->count == 256)
                continue;
            size_t n = (size_t)(end - (line + 7));
            if (!n || n > 32 || (n & 1))
                continue;
            DpHistoryEntry e = {0};
            bool valid = true;
            for (size_t i = 0; i < n; i++) {
                int c = tolower((unsigned char)line[7 + i]);
                int d = isdigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
                if (d < 0) {
                    valid = false;
                    break;
                }
                e.build[i / 2] |= (uint8_t)(d << ((i & 1) ? 0 : 4));
            }
            if (valid) {
                entry = &s->entries[s->count++];
                *entry = e;
            }
        } else if (entry) {
            unsigned long long program;
            unsigned value;
            if (sscanf(line, "program_id = %llx", &program) == 1)
                entry->program = program;
            else if (sscanf(line, "launches = %u", &value) == 1)
                entry->launches = value;
            else if (sscanf(line, "order = %u", &value) == 1) {
                entry->order = value;
                if (value >= s->order)
                    s->order = value + 1;
            }
        }
    }
    fclose(f);
}
void dp_history_record(DpStore *s, const DpSample *sample) {
    static const uint8_t zero[16];
    if (!sample->pid) {
        s->last_pid = 0;
        return;
    }
    if (sample->pid == s->last_pid || !sample->program || !memcmp(sample->build, zero, 16))
        return;
    unsigned index = 256;
    for (unsigned i = 0; i < s->count; i++)
        if (!memcmp(s->entries[i].build, sample->build, 16)) {
            index = i;
            break;
        }
    if (index == 256) {
        if (s->count < 256)
            index = s->count++;
        else {
            index = 0;
            for (unsigned i = 1; i < 256; i++)
                if (s->entries[i].order < s->entries[index].order)
                    index = i;
        }
        s->entries[index] = (DpHistoryEntry){0};
    }
    DpHistoryEntry *e = &s->entries[index];
    memcpy(e->build, sample->build, 16);
    e->program = sample->program;
    if (e->launches < UINT32_MAX)
        e->launches++;
    e->order = s->order++;
    FILE *f = fopen(DP_HISTORY ".tmp", "w");
    if (!f)
        return;
    for (unsigned i = 0; i < s->count; i++) {
        e = &s->entries[i];
        fputs("[build.", f);
        for (unsigned j = 0; j < 16; j++)
            fprintf(f, "%02X", e->build[j]);
        fprintf(f, "]\nprogram_id = %016llX\nlaunches = %u\norder = %u\n\n",
                (unsigned long long)e->program, e->launches, e->order);
    }
    bool ok = !ferror(f);
    if (fclose(f) != 0)
        ok = false;
    if (ok) {
        unlink(DP_HISTORY);
        if (rename(DP_HISTORY ".tmp", DP_HISTORY) == 0)
            s->last_pid = sample->pid;
    }
}
void dp_log(DpStore *s, DpCore *c, uint64_t now) {
    if (!c->settings.global.log)
        return;
    uint64_t reg_pid = c->registered ? c->registration.process_id : 0;
    if (s->logged && s->flags == c->status.flags && s->logged_pid == c->sample.pid &&
        s->logged_registration == reg_pid && s->logged_program == c->status.program_id &&
        now - s->last_log < 60000)
        return;
    struct stat info;
    bool rotate = stat(DP_LOG, &info) == 0 && info.st_size > 16 * 1024 * 1024;
    FILE *f = fopen(DP_LOG, rotate ? "w" : "a");
    if (!f) {
        c->log.lost++;
        return;
    }
    int written =
        fprintf(f, "v=%u t=%llu program=%016llX pid=%llu reg_pid=%llu flags=%08X mode=%u op=%u perf=%u focus=%u\n",
                DP_VERSION, (unsigned long long)now, (unsigned long long)c->status.program_id,
                (unsigned long long)c->sample.pid,
                (unsigned long long)(c->registered ? c->registration.process_id : 0), c->status.flags,
                c->status.mode, c->status.report_op, c->status.report_perf, c->sample.focus.reason);
    bool ok = written >= 0;
    if (fclose(f) != 0)
        ok = false;
    if (!ok) {
        c->log.lost++;
        return;
    }
    if (stat(DP_LOG, &info) == 0)
        c->log.sd_size = (uint64_t)info.st_size;
    s->last_log = now;
    s->logged_pid = c->sample.pid;
    s->logged_registration = reg_pid;
    s->logged_program = c->status.program_id;
    s->flags = c->status.flags;
    s->logged = true;
}
