#include "settings.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *modes[] = {"system", "docked", "handheld", "handheld_plus"};
static const char *hooks[] = {"none", "log", "spoof"};
static const char *methods[] = {"auto", "slot", "code"};
static const char *forces[] = {"none", "docked", "handheld"};
static const char *mailboxes[] = {"dmnt", "poll"};
static const char *ids[] = {"ldr", "module"};

void dp_defaults(DpSettings *s) {
    memset(s, 0, sizeof(*s));
    s->global = (DockPerfGlobal){.enabled = 1,
                                 .log = 1,
                                 .battery_min_pct = 25,
                                 .interval_ms = 1000,
                                 .soc_limit_c = 75,
                                 .soc_resume_c = 65};
    s->defaults = (DockPerfProfile){
        .set_mask = DockPerfField_All, .notify = 1, .gpu_hz = 1007250000u, .mem_hz = 3200000000u};
    // System mode passes through the actual mode until an explicit selection.
    s->options = (DpOptions){.hook = 2, .op = 1, .perf = 1, .inject = 1};
}
bool dp_global_valid(const DockPerfGlobal *g) {
    return g->enabled <= 1 && g->log <= 1 && g->diag <= 1 && g->battery_min_pct >= 1 &&
           g->battery_min_pct <= 100 && g->interval_ms >= 250 && g->interval_ms <= 10000 &&
           g->soc_limit_c >= 50 && g->soc_limit_c <= 90 && g->soc_resume_c >= 40 &&
           g->soc_resume_c < g->soc_limit_c;
}
void dp_activate_profile(DpSettings *s, const DockPerfProfile *p) {
    if ((p->set_mask & DockPerfField_Mode) && p->mode != DockPerfMode_System) {
        s->global.enabled = 1;
        s->options.hook = 2;
        s->options.op = s->options.perf = s->options.inject = 1;
        s->options.force = 0;
    }
}
bool dp_profile_valid(const DockPerfProfile *p) {
    uint32_t mask = p->set_mask;
    if (p->key.kind > 2 || (mask & ~DockPerfField_All))
        return false;
    if (p->key.kind == 2) {
        uint64_t id, tail;
        memcpy(&id, p->key.key, 8);
        memcpy(&tail, p->key.key + 8, 8);
        if (!id || tail)
            return false;
    }
    if ((mask & 1) && p->mode > 3)
        return false;
    if ((mask & 2) && p->notify > 1)
        return false;
    if ((mask & 32) && p->battery > 1)
        return false;
    const uint32_t hz[] = {p->cpu_hz, p->gpu_hz, p->mem_hz};
    for (unsigned i = 0; i < 3; i++)
        if ((mask & (4u << i)) && hz[i] && hz[i] < 100000000)
            return false;
    return true;
}
int dp_find(const DpSettings *s, const DockPerfKey *k) {
    for (unsigned i = 0; i < s->count; i++)
        if (s->profiles[i].key.kind == k->kind && !memcmp(s->profiles[i].key.key, k->key, 16))
            return (int)i;
    return -1;
}
static void merge(DockPerfProfile *a, const DockPerfProfile *b) {
    if (b->set_mask & 1)
        a->mode = b->mode;
    if (b->set_mask & 2)
        a->notify = b->notify;
    if (b->set_mask & 4)
        a->cpu_hz = b->cpu_hz;
    if (b->set_mask & 8)
        a->gpu_hz = b->gpu_hz;
    if (b->set_mask & 16)
        a->mem_hz = b->mem_hz;
    if (b->set_mask & 32)
        a->battery = b->battery;
}
bool dp_set(DpSettings *s, const DockPerfProfile *p) {
    if (!dp_profile_valid(p))
        return false;
    if (!p->key.kind) {
        merge(&s->defaults, p);
        return true;
    }
    int i = dp_find(s, &p->key);
    if (i < 0) {
        if (s->count == DP_PROFILES)
            return false;
        i = (int)s->count++;
    }
    s->profiles[i] = *p;
    memset(s->profiles[i].key.reserved, 0, 7);
    memset(s->profiles[i].reserved, 0, 1);
    return true;
}
bool dp_delete(DpSettings *s, const DockPerfKey *k) {
    int i = dp_find(s, k);
    if (i < 0)
        return false;
    s->count--;
    memmove(&s->profiles[i], &s->profiles[i + 1], (s->count - (unsigned)i) * sizeof(*s->profiles));
    memset(&s->profiles[s->count], 0, sizeof(*s->profiles));
    return true;
}
DockPerfProfile dp_resolve(const DpSettings *s, uint64_t program, const uint8_t *build,
                           uint8_t *source) {
    DockPerfProfile p = s->defaults;
    DockPerfKey key = {.kind = 2};
    memcpy(key.key, &program, 8);
    *source = 0;
    int i = program ? dp_find(s, &key) : -1;
    if (i >= 0) {
        merge(&p, &s->profiles[i]);
        *source = 2;
    }
    if (build) {
        key = (DockPerfKey){.kind = 1};
        memcpy(key.key, build, 16);
        i = dp_find(s, &key);
        if (i >= 0) {
            merge(&p, &s->profiles[i]);
            *source = 1;
        }
    }
    p.key = (DockPerfKey){.kind = *source};
    p.set_mask = DockPerfField_All;
    return p;
}
static char *strip(char *p) {
    while (isspace((unsigned char)*p))
        p++;
    size_t n = strlen(p);
    while (n && isspace((unsigned char)p[n - 1]))
        p[--n] = 0;
    return p;
}
static bool number(const char *p, uint32_t *out) {
    if (!isdigit((unsigned char)*p))
        return false;
    errno = 0;
    char *end;
    unsigned long long n = strtoull(p, &end, 10);
    if (errno || *end || n > UINT32_MAX)
        return false;
    *out = (uint32_t)n;
    return true;
}
static int choice(const char *p, const char *const *names, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        if (!strcmp(p, names[i]))
            return (int)i;
    return -1;
}
static bool profile_field(DockPerfProfile *p, const char *k, const char *v) {
    if (!strcmp(k, "mode")) {
        int i = choice(v, modes, 4);
        if (i < 0)
            return false;
        p->mode = (uint8_t)i;
        p->set_mask |= 1;
        return true;
    }
    uint32_t n;
    if (!strcmp(k, "notify") || !strcmp(k, "battery")) {
        if (!number(v, &n) || n > 1)
            return false;
        if (*k == 'n') {
            p->notify = (uint8_t)n;
            p->set_mask |= 2;
        } else {
            p->battery = (uint8_t)n;
            p->set_mask |= 32;
        }
        return true;
    }
    const char *names[] = {"cpu_hz", "gpu_hz", "mem_hz"};
    for (unsigned i = 0; i < 3; i++)
        if (!strcmp(k, names[i])) {
            if (!number(v, &n))
                return false;
            if (i == 0)
                p->cpu_hz = n;
            else if (i == 1)
                p->gpu_hz = n;
            else
                p->mem_hz = n;
            p->set_mask |= 4u << i;
            return true;
        }
    return true;
}
static bool global_field(DockPerfGlobal *g, const char *k, const char *v) {
    const char *names[] = {"enabled",     "log",         "diag",        "battery_min_pct",
                           "interval_ms", "soc_limit_c", "soc_resume_c"};
    int i = choice(k, names, 7);
    if (i < 0)
        return true;
    uint32_t n;
    if (!number(v, &n))
        return false;
    if (i < 4 && n > 255)
        return false;
    switch (i) {
    case 0:
        g->enabled = n;
        break;
    case 1:
        g->log = n;
        break;
    case 2:
        g->diag = n;
        break;
    case 3:
        g->battery_min_pct = n;
        break;
    case 4:
        g->interval_ms = n;
        break;
    case 5:
        g->soc_limit_c = n;
        break;
    case 6:
        g->soc_resume_c = n;
        break;
    }
    return true;
}
static bool option_field(DpOptions *o, const char *k, const char *v) {
    const char *names[] = {"hook",   "hook_method", "spoof_op", "spoof_perf",
                           "inject", "mailbox",     "identify", "force_mode"};
    int i = choice(k, names, 8), n = -1;
    uint32_t b;
    switch (i) {
    case 0:
        n = choice(v, hooks, 3);
        break;
    case 1:
        n = choice(v, methods, 3);
        break;
    case 5:
        n = choice(v, mailboxes, 2);
        break;
    case 6:
        n = choice(v, ids, 2);
        break;
    case 7:
        n = choice(v, forces, 3);
        break;
    case -1:
        return true;
    default:
        if (number(v, &b) && b <= 1)
            n = (int)b;
        break;
    }
    if (n < 0)
        return false;
    switch (i) {
    case 0:
        o->hook = n;
        break;
    case 1:
        o->method = n;
        break;
    case 2:
        o->op = n;
        break;
    case 3:
        o->perf = n;
        break;
    case 4:
        o->inject = n;
        break;
    case 5:
        o->poll = n;
        break;
    case 6:
        o->module_id = n;
        break;
    case 7:
        o->force = n;
        break;
    }
    return true;
}
static bool hex_key(const char *p, bool program, DockPerfKey *key) {
    size_t n = strlen(p);
    if ((program && n != 16) || (!program && (!n || n > 64 || (n & 1))))
        return false;
    *key = (DockPerfKey){.kind = program ? 2 : 1};
    uint64_t id = 0;
    for (size_t i = 0; i < n; i++) {
        int c = tolower((unsigned char)p[i]);
        int d = isdigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0)
            return false;
        if (program)
            id = (id << 4) | (unsigned)d;
        else if (i < 32)
            key->key[i / 2] |= (uint8_t)(d << ((i & 1) ? 0 : 4));
    }
    if (program) {
        if (!id)
            return false;
        memcpy(key->key, &id, 8);
    }
    return true;
}
// Each section is a transaction: invalid fields discard the complete section.
static void commit(DpSettings *s, const DpSettings *candidate, const DockPerfProfile *p, int kind,
                   bool valid) {
    if (!valid)
        return;
    if (kind == 1 && dp_global_valid(&candidate->global)) {
        s->global = candidate->global;
        s->clock_control=candidate->clock_control;
    }
    if (kind == 2 && dp_profile_valid(&candidate->defaults))
        s->defaults = candidate->defaults;
    if (kind == 3)
        s->options = candidate->options;
    if (kind == 4)
        (void)dp_set(s, p);
}
bool dp_parse(FILE *f, DpSettings *s) {
    DpSettings candidate = *s;
    DockPerfProfile p = {0};
    int kind = 0;
    bool valid = true;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        if (!strchr(line, '\n') && !feof(f)) {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
            valid = false;
            continue;
        }
        line[strcspn(line, ";#")] = 0;
        char *t = strip(line);
        if (!*t)
            continue;
        if (*t == '[') {
            commit(s, &candidate, &p, kind, valid);
            candidate = *s;
            p = (DockPerfProfile){0};
            kind = 0;
            valid = true;
            size_t n = strlen(t);
            if (n < 3 || t[n - 1] != ']')
                continue;
            t[n - 1] = 0;
            t = strip(t + 1);
            if (!strcmp(t, "global"))
                kind = 1;
            else if (!strcmp(t, "default"))
                kind = 2;
            else if (!strcmp(t, "test"))
                kind = 3;
            else if (!strncmp(t, "game.", 5)) {
                kind = 4;
                valid = hex_key(t + 5, true, &p.key);
            } else if (!strncmp(t, "build.", 6)) {
                kind = 4;
                valid = hex_key(t + 6, false, &p.key);
            }
            continue;
        }
        if (!kind)
            continue;
        char *v = strchr(t, '=');
        if (!v) {
            valid = false;
            continue;
        }
        *v++ = 0;
        t = strip(t);
        v = strip(v);
        bool ok = true;
        switch (kind) {
        case 1:
            if (!strcmp(t,"clock_control")) {
                if (!strcmp(v,"external")) candidate.clock_control.owner=0;
                else if (!strcmp(v,"dockperf")) candidate.clock_control.owner=1;
                else ok=false;
            } else if (!strcmp(t,"uncapped_clocks")) {
                uint32_t value; ok=number(v,&value)&&value<=1;
                if(ok)candidate.clock_control.uncapped=value;
            } else ok = global_field(&candidate.global, t, v);
            break;
        case 2:
            ok = profile_field(&candidate.defaults, t, v);
            break;
        case 3:
            ok = option_field(&candidate.options, t, v);
            break;
        case 4:
            ok = profile_field(&p, t, v);
            break;
        }
        valid = valid && ok;
    }
    commit(s, &candidate, &p, kind, valid);
    return !ferror(f);
}
static void profile_out(FILE *f, const DockPerfProfile *p) {
    if (p->set_mask & 1)
        fprintf(f, "mode = %s\n", modes[p->mode]);
    if (p->set_mask & 2)
        fprintf(f, "notify = %u\n", p->notify);
    if (p->set_mask & 4)
        fprintf(f, "cpu_hz = %u\n", p->cpu_hz);
    if (p->set_mask & 8)
        fprintf(f, "gpu_hz = %u\n", p->gpu_hz);
    if (p->set_mask & 16)
        fprintf(f, "mem_hz = %u\n", p->mem_hz);
    if (p->set_mask & 32)
        fprintf(f, "battery = %u\n", p->battery);
}
bool dp_write(FILE *f, const DpSettings *s) {
    const DockPerfGlobal *g = &s->global;
    const DpOptions *o = &s->options;
    fprintf(f,
            "[global]\nenabled = %u\nlog = %u\ndiag = %u\nbattery_min_pct = %u\ninterval_ms = "
            "%u\nsoc_limit_c = %u\nsoc_resume_c = %u\nclock_control = %s\nuncapped_clocks = %u\n\n[default]\n",
            g->enabled, g->log, g->diag, g->battery_min_pct, g->interval_ms, g->soc_limit_c,
            g->soc_resume_c,s->clock_control.owner?"dockperf":"external",s->clock_control.uncapped);
    profile_out(f, &s->defaults);
    for (unsigned i = 0; i < s->count; i++) {
        const DockPerfProfile *p = &s->profiles[i];
        if (p->key.kind == 2) {
            uint64_t id;
            memcpy(&id, p->key.key, 8);
            fprintf(f, "\n[game.%016llX]\n", (unsigned long long)id);
        } else {
            fputs("\n[build.", f);
            for (unsigned j = 0; j < 16; j++)
                fprintf(f, "%02X", p->key.key[j]);
            fputs("]\n", f);
        }
        profile_out(f, p);
    }
    fprintf(f,
            "\n[test]\nhook = %s\nhook_method = %s\nspoof_op = %u\nspoof_perf = %u\ninject = "
            "%u\nmailbox = %s\nidentify = %s\nforce_mode = %s\n",
            hooks[o->hook], methods[o->method], o->op, o->perf, o->inject, mailboxes[o->poll],
            ids[o->module_id], forces[o->force]);
    return !ferror(f);
}
bool dp_load(const char *path, DpSettings *s) {
    FILE *f = fopen(path, "r");
    char tmp[256];
    if (!f && errno == ENOENT) {
        if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
            return false;
        f = fopen(tmp, "r");
    }
    if (!f)
        return false;
    DpSettings next;
    dp_defaults(&next);
    bool ok = dp_parse(f, &next);
    ok = fclose(f) == 0 && ok;
    if (ok)
        *s = next;
    return ok;
}
bool dp_save(const char *path, const DpSettings *s) {
    char tmp[256];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
        return false;
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    bool ok = dp_write(f, s);
    if (fflush(f) != 0)
        ok = false;
    if (fclose(f) != 0)
        ok = false;
    if (!ok) {
        unlink(tmp);
        return false;
    }
    if (unlink(path) != 0 && errno != ENOENT)
        return false;
    return rename(tmp, path) == 0;
}
