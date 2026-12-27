#ifndef R5K_DOOR_RETREAT_TRACE_H
#define R5K_DOOR_RETREAT_TRACE_H

// A trace outlives the handoff, including solo plans whose Open leaves the queue.
// Match the same plan slot under door_sync_lock. Only inspect the live hook argument.
typedef struct {
    uint32_t id, type, flags, code;
    int index;
    unsigned char triggered;
} DoorTraceAction;

typedef struct {
    uint32_t flags, lock, target;
    float target_health;
    int cursor, points, count;
    DoorTraceAction queue[3];
    uint32_t pie;
    float pie_point[3];
    float origin[3], next[3], body[3], look[3], aim[3], goal[3], head[3];
    bool has_next;
} DoorTraceSample;

typedef struct {
    uintptr_t human, server, map;
    uint32_t owner, door, opening, barrier, start, last, records;
    float point[2];
    DoorTraceSample previous;
} DoorTrace;

static DoorTrace door_traces[sizeof door_sync_plans / sizeof *door_sync_plans];
static bool door_trace_ready;
static int door_triggered_offset;

static bool door_trace_enabled(void) {
    return door_trace_ready && atomic_load_explicit(&door_retreat_logging, memory_order_relaxed);
}

static void door_trace_reset(void) {
    AcquireSRWLockExclusive(&door_sync_lock);
    memset(door_traces, 0, sizeof door_traces);
    ReleaseSRWLockExclusive(&door_sync_lock);
}

static void door_trace_begin(unsigned slot, const DoorSyncPlan *plan, uintptr_t human,
                             uintptr_t server, uintptr_t map, uint32_t tick) {
    door_traces[slot] = (DoorTrace){
        .human=human, .server=server, .map=map, .start=tick, .owner=plan->owner,
        .door=plan->door, .opening=plan->opening_id, .barrier=plan->barrier_id,
        .point={plan->target[0], plan->target[1]}
    };
}

// Same DK2 1.16 server fields as Gameplay Tweaks' WAIT-FACING trace.
static bool door_trace_read(uintptr_t human, DoorTraceSample *s) {
    uintptr_t list=0, brain=0, target=0;
    int brain_type=0;
    memset(s, 0, sizeof *s);
    if (!read_at(human+0x1fc, &s->flags, 4) || !read_at(human+0x200, &s->lock, 4) ||
        !read_at(human+0x6c, s->origin, 12) || !read_at(human+0x90, s->body, 12) ||
        !read_at(human+0x224, s->look, 12) || !read_at(human+0x240, s->aim, 12) ||
        !read_at(human+0x24c, s->goal, 12) || !read_at(human+0x274, s->head, 12) ||
        !read_at(human+0x15c, &s->cursor, 4) || !read_at(human+0x180, &s->points, 4) ||
        !read_at(human+0x14c0, &brain, 8) || !read_at(human+0x1538, &s->count, 4) ||
        s->count<0 || s->count>4096 || s->points<0 || s->points>8192) return false;

    if (s->cursor>=0 && s->cursor<s->points) {
        uintptr_t points=0;
        s->has_next=read_at(human+0x178, &points, 8) && points &&
            read_at(points+(uintptr_t)s->cursor*12, s->next, 12);
    }
    if (brain && !read_at(brain+0x10, &brain_type, 4)) return false;
    if (brain_type==2) {
        if (!read_at(brain+0x58, &target, 8)) return false;
        if (target && (!read_at(target+16, &s->target, 4) ||
                       !read_at(target+0x28, &s->target_health, 4))) return false;
    }
    if (s->count && (!read_at(human+0x1530, &list, 8) || !list)) return false;
    for (int i=0; i<s->count && i<3; ++i) {
        uintptr_t item=0;
        DoorTraceAction *a=&s->queue[i];
        if (!read_at(list+8*i, &item, 8) || !item || !read_at(item+16, &a->id, 4) ||
            !read_at(item+0x13c, &a->type, 4) || !read_at(item+0x170, &a->flags, 4) ||
            !read_at(item+0x174, &a->code, 4) || !read_at(item+0x184, &a->index, 4) ||
            !read_at(item+door_triggered_offset, &a->triggered, 1))
            return false;
        if (a->type==6 && !s->pie) {
            s->pie=a->id;
            if (!read_at(item+0x144, s->pie_point, 12)) return false;
        }
    }
    return true;
}

static void door_trace_command(const DK2ML_Regs *regs, uint32_t tick, uint32_t owner) {
    float dir[3]={0};
    bool valid=read_at(regs->rdx, dir, sizeof dir);
    uintptr_t caller=regs->stack[0];
    MEMORY_BASIC_INFORMATION memory={0};
    char path[MAX_PATH]={0};
    const char *module="unknown";
    if (VirtualQuery((void *)caller, &memory, sizeof memory) && memory.Type==MEM_IMAGE &&
        GetModuleFileNameA((HMODULE)memory.AllocationBase, path, MAX_PATH)) {
        path[MAX_PATH-1]=0;
        const char *slash=strrchr(path, '\\');
        module=slash ? slash+1 : path;
    }
    api->Log("DOOR-AIM command t=%u owner=%u return=%s+0x%llx valid=%d requested=(%.3f,%.3f)",
             tick, owner, module, (unsigned long long)(caller-(uintptr_t)memory.AllocationBase),
             valid, dir[0], dir[2]);
}

static void door_trace_log(const DoorTrace *trace, const char *phase, uint32_t tick) {
    const DoorTraceSample *s=&trace->previous;
    const DoorTraceAction *a=s->queue;
    api->Log("DOOR-AIM %s t=%u owner=%u door=%u open=%u barrier=%u point=(%.3f,%.3f) pie=%u(%.3f,%.3f) "
             "lock=%u flags=%x target=%u hp=%.2f route=%d/%d pos=(%.3f,%.3f) next=%d(%.3f,%.3f) "
             "body=(%.3f,%.3f) lookGoal=(%.3f,%.3f) aim=(%.3f,%.3f) aimGoal=(%.3f,%.3f) "
             "headGoal=(%.3f,%.3f) count=%d queue[id/type/flags/code/index/triggered]="
             "%u/%u/%x/%u/%d/%d,%u/%u/%x/%u/%d/%d,%u/%u/%x/%u/%d/%d",
             phase, tick, trace->owner, trace->door, trace->opening, trace->barrier,
             trace->point[0], trace->point[1], s->pie, s->pie_point[0], s->pie_point[2],
             s->lock, s->flags, s->target, s->target_health,
             s->cursor, s->points, s->origin[0], s->origin[2], s->has_next, s->next[0], s->next[2],
             s->body[0], s->body[2], s->look[0], s->look[2], s->aim[0], s->aim[2],
             s->goal[0], s->goal[2], s->head[0], s->head[2], s->count,
             a[0].id, a[0].type, a[0].flags, a[0].code, a[0].index, a[0].triggered,
             a[1].id, a[1].type, a[1].flags, a[1].code, a[1].index, a[1].triggered,
             a[2].id, a[2].type, a[2].flags, a[2].code, a[2].index, a[2].triggered);
}

static void door_trace_sample(uintptr_t human, const char *phase, const DK2ML_Regs *command,
                              bool force) {
    if (!human || !door_trace_enabled()) return;
    DoorTrace snapshot;
    snapshot.human=0;
    uint32_t tick=0;
    bool failed=false;
    AcquireSRWLockExclusive(&door_sync_lock);
    for (unsigned i=0; i<sizeof door_traces / sizeof *door_traces; ++i) {
        DoorTrace *trace=&door_traces[i];
        if (trace->human!=human) continue;
        uintptr_t server=0, client=0, map=0;
        uint32_t owner=0;
        if (!read_at(image+0x1110df8, &server, 8) || server!=trace->server ||
            !read_at(door_client_slot, &client, 8) || !client ||
            !read_at(client+0x28, &map, 8) || map!=trace->map ||
            !read_at(human+16, &owner, 4) || owner!=trace->owner ||
            !read_at(server+8, &tick, 4) || tick-trace->start>2500u) {
            trace->human=0;
            break;
        }
        DoorTraceSample sample;
        failed=!door_trace_read(human, &sample);
        // Keep both sides of the first orientation calls even when the goal stays put.
        if (!failed && !force && tick-trace->start>250u && tick-trace->last<200u &&
            !memcmp(&trace->previous, &sample, sizeof sample)) break;
        trace->previous=sample;
        trace->last=tick;
        ++trace->records;
        snapshot=*trace;
        if (trace->records>=512) trace->human=0;
        break;
    }
    ReleaseSRWLockExclusive(&door_sync_lock);
    if (!snapshot.human || !door_trace_enabled()) return;
    if (command) door_trace_command(command, tick, snapshot.owner);
    if (failed) api->Log("DOOR-AIM %s t=%u owner=%u sample unavailable", phase, tick, snapshot.owner);
    else door_trace_log(&snapshot, phase, tick);
    if (snapshot.records==512) api->Log("DOOR-AIM owner=%u trace limit reached", snapshot.owner);
}

static void door_trace_before(DK2ML_Regs *regs, const char *phase, bool command) {
    regs->scratch[0]=0;
    if (!door_trace_enabled()) return;
    regs->scratch[0]=regs->rcx;
    door_trace_sample(regs->rcx, phase, command ? regs : NULL, command);
}

static int door_trace_update_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    door_trace_before(regs, "update-before", false);
    return DK2ML_CALL_ORIGINAL;
}

static void door_trace_update_post(DK2ML_Regs *regs, void *user) {
    (void)user;
    door_trace_sample(regs->scratch[0], "update-after", NULL, false);
}

static int door_trace_command_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    door_trace_before(regs, "command-before", true);
    return DK2ML_CALL_ORIGINAL;
}

static void door_trace_command_post(DK2ML_Regs *regs, void *user) {
    (void)user;
    door_trace_sample(regs->scratch[0], "command-after", NULL, true);
}

static void door_trace_orientation_post(DK2ML_Regs *regs, void *user) {
    (void)user;
    door_trace_sample(regs->scratch[0], "orientation-after", NULL, false);
}

static void door_trace_install(void) {
    door_triggered_offset=api->GetFieldOffset("ActionWP_Server","m_alreadyTriggered");
    if (door_triggered_offset<0 || door_triggered_offset>=0x1000 ||
        api->GetFieldOffset("Human_Server","m_lookLockOwner")!=0x200 ||
        api->GetFieldOffset("Human_Server","m_lookDirection")!=0x20c ||
        api->GetFieldOffset("Human_Server","m_aimDirection")!=0x234 ||
        api->GetFieldOffset("Human_Server","m_headDirection")!=0x25c ||
        api->GetFieldOffset("DirectionInterpolator","current")!=0x0c ||
        api->GetFieldOffset("DirectionInterpolator","next")!=0x18 ||
        api->GetFieldOffset("Human_Server","m_pBrain")!=0x14c0 ||
        api->GetFieldOffset("AI::Brain","m_eBrainType")!=0x10 ||
        api->GetFieldOffset("AI::BrainPlayer","m_currentTarget")!=0x58 ||
        api->GetFieldOffset("AI::sFirearmTarget","pHuman")!=0 ||
        api->GetFieldOffset("sActionWP","direction")!=8 ||
        api->GetFieldOffset("sActionWP","wpIndex")!=0x48 ||
        api->GetFieldOffset("sActionWP","gocode")!=0x38 ||
        api->GetFieldOffset("Entity_Common","m_health")!=0x28 ||
        api->GetFieldOffset("Entity_Common","m_forward")!=0x90 ||
        api->GetFieldOffset("Entity_Common","m_origin")!=0x6c) {
        api->Log("DOOR-AIM diagnostics unavailable: server field mismatch");
        return;
    }
    bool update=hook_named("Human_Server::Update", 0x2e1b20, door_trace_update_pre, door_trace_update_post);
    bool command=hook_named("Human_Server::CmdAimInDirection", 0x2eab90, door_trace_command_pre, door_trace_command_post);
    door_trace_ready=true;
    api->Log("DOOR-AIM orientation ready, update=%d command=%d", update, command);
}
#endif
