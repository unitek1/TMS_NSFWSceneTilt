// SPDX-License-Identifier: GPL-3.0-only
// This scope wraps the game's player VR pass, before its first node update.
// It does not replace VRIK's private camera callback or change tracking poses.
namespace VRViewWindow {
struct Request {
    RE::NiPointer<RE::NiAVObject> body;
    RE::NiTransform before{}, after{};
    std::uint64_t epoch=0, revision=0, invalidation=0;
    bool valid=false;
};
struct Ownership {
    RE::NiPointer<RE::NiAVObject> node, parent;
    RE::NiPoint3 before{}, written{};
} owned;
inline thread_local Request* current=nullptr;
inline void (*original)(RE::PlayerCharacter*)=nullptr;
inline bool installed=false;
inline std::atomic<bool> hasOwned{false};
inline std::atomic<std::uint64_t> invalidation{0};
inline std::atomic<std::uint64_t> busy{0};
inline std::uint64_t applied=0,released=0,conflicts=0,rejected=0;

RE::VR_NODE_DATA* Nodes() {
    auto* player=RE::PlayerCharacter::GetSingleton();
    return player?player->GetVRNodeData():nullptr;
}
bool Contains(RE::NiAVObject* parent,RE::NiAVObject* node) {
    for(unsigned i=0;node && i<kMaxHierarchyDepth;++i,node=node->parent)if(node==parent)return true;
    return false;
}
void Refresh(RE::NiAVObject* node,bool neutralizeHistory=false) {
    RE::NiUpdateData data{};
    // VR CA7000: bit 1 forces the previous-world snapshot even in the same frame.
    // Bit 13 disables collision updates; bit 0 (controllers) deliberately stays off.
    data.flags=static_cast<RE::NiUpdateData::Flag>(0x2002);
    node->UpdateDownwardPass(data,0);
    // First pass removes our position from current world; second makes previous
    // world neutral too. Both use the engine's normal transform propagation.
    if(neutralizeHistory)node->UpdateDownwardPass(data,0);
}
void Release(bool allowWrite) {
    if(!owned.node)return;
    auto* nodes=allowWrite?Nodes():nullptr;
    if(nodes && nodes->HeightOffsetNode.get()==owned.node.get() && owned.node->parent==owned.parent.get()) {
        auto next=owned.node->local.translate;
        unsigned restored=0;
        const auto axis=[&](float& value,float written,float before) {
            if(std::isfinite(value) && std::fabs(value-written)<=0.001f){value=before;++restored;}
            else ++conflicts;
        };
        axis(next.x,owned.written.x,owned.before.x);
        axis(next.y,owned.written.y,owned.before.y);
        axis(next.z,owned.written.z,owned.before.z);
        if(restored){owned.node->local.translate=next;Refresh(owned.node.get(),true);++released;}
    }
    owned={};hasOwned.store(false);
}
bool ViewMode() {
    auto* api=NSTVR::API();
    return api && api->getSettingDouble("lockHmdToBody")==1 && api->getSettingDouble("lockPosition")==2;
}
void Reject(const char* reason) {
    ++rejected;
    static std::uint64_t epoch=0,revision=0;
    if(epoch!=activeStartEpoch.load() || revision!=stageRevision) {
        epoch=activeStartEpoch.load();revision=stageRevision;
        spdlog::warn("[VR] Camera correction skipped: {}",reason);
    }
}
void Record(RE::NiAVObject* body,const RE::NiTransform& before,const RE::NiTransform& after,std::uint64_t epoch) {
    if(!current || !ViewMode())return;
    current->body.reset(body);current->before=before;current->after=after;
    current->epoch=epoch;current->revision=stageRevision;current->valid=true;
}
void Apply(const Request& request) {
    if(request.invalidation!=invalidation.load() || !request.valid || !ViewMode() || !VRPlayerStageLive() || request.epoch!=activeStartEpoch.load() || request.revision!=stageRevision)return;
    auto* state=StageActor(kPlayerID);auto* nodes=Nodes();
    if(!state || !NpcTopologyUnchanged(*state) || state->npcParent.get()!=request.body.get() || !nodes || !nodes->HeightOffsetNode || !nodes->HmdNode)return;
    auto* offset=nodes->HeightOffsetNode.get();auto* hmd=nodes->HmdNode.get();auto* parent=offset->parent;
    if(!parent || !Contains(offset,hmd) || Contains(offset,request.body.get()) || Contains(request.body.get(),offset)) {Reject("HIERARCHY");return;}
    const auto& before=request.before;const auto& after=request.after;const auto parentFrame=parent->world;
    const auto valid=[](const RE::NiTransform& t){return Finite(t.rotate) && Finite(t.translate) && std::isfinite(t.scale) && t.scale>0.01f;};
    if(!valid(before) || !valid(after) || !valid(parentFrame) || !Finite(hmd->world.translate)){Reject("INVALID_TRANSFORM");return;}
    if(Distance(request.body->world.translate,after.translate)>0.1f || RotationError(request.body->world.rotate,after.rotate)>0.01f) {Reject("BODY_CHANGED_AFTER_VRIK");return;}
    const auto neutral=hmd->world.translate;
    const auto relative=Mul(Rotate(Transpose3(before.rotate),Sub(neutral,before.translate)),1.f/before.scale);
    const auto target=Add(after.translate,Rotate(after.rotate,Mul(relative,after.scale)));
    const auto delta=Sub(target,neutral);
    if(!Finite(delta) || Distance(target,neutral)>64.f){Reject("DELTA_OVER_64_OR_INVALID");return;}
    const auto localDelta=Mul(Rotate(Transpose3(parentFrame.rotate),delta),1.f/parentFrame.scale);
    const auto baseline=offset->local.translate;const auto written=Add(baseline,localDelta);
    if(!Finite(baseline) || !Finite(written)){Reject("INVALID_LOCAL");return;}
    const auto bodyPosition=request.body->world.translate;
    owned.node.reset(offset);owned.parent.reset(parent);owned.before=baseline;owned.written=written;
    hasOwned.store(true);
    offset->local.translate=written;Refresh(offset);
    const auto residual=Distance(target,hmd->world.translate);
    const auto bodyMoved=Distance(bodyPosition,request.body->world.translate);
    if(!std::isfinite(residual) || residual>0.5f || !std::isfinite(bodyMoved) || bodyMoved>0.01f) {
        Release(true);Reject("TARGET_OR_BODY_CHECK");return;
    }
    ++applied;
}
void Run(RE::PlayerCharacter* player) {
    if(current || (!activeSession.load() && !hasOwned.load())){original(player);return;}
    {
        std::unique_lock<std::recursive_mutex> lock(stageGraphMutex,std::try_to_lock);
        if(!lock.owns_lock()){++busy;original(player);return;}
        Release(true);
    }
    Request request;request.invalidation=invalidation.load();
    struct Scope {Scope(Request& r){current=&r;}~Scope(){current=nullptr;}} scope(request);
    // Do not hold an NST lock while the outer engine/HIGGS pass runs.
    original(player);
    std::unique_lock<std::recursive_mutex> lock(stageGraphMutex,std::try_to_lock);
    if(!lock.owns_lock()){++busy;return;}
    Apply(request);
}

void Install() {
    static bool attempted=false;
    if(attempted || !REL::Module::IsVR())return;
    attempted=true;
    const auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    constexpr unsigned char expected[5]={0xe8,0x38,0xc9,0x07,0};
    constexpr unsigned char prologue[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x83,0xec,0x20};
    unsigned char code[sizeof(prologue)]{};SIZE_T count=0;
    if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(base+0x6c6910),code,sizeof(code),&count) || count!=sizeof(code) || std::memcmp(code,prologue,sizeof(code))){spdlog::warn("[NSTViewWindow] unavailable: VR player-pass prologue mismatch; no hook installed");return;}
    original=reinterpret_cast<decltype(original)>(base+0x6c6910);
    installed=NSTVR::PatchCall(base,0x649fd3,expected,reinterpret_cast<void*>(Run));
    if(!installed)spdlog::warn("[VR] Camera correction unavailable: player-pass hook was not installed");
}
} // namespace VRViewWindow

void ReleaseVRViewOnLoad(bool beforeLoad) {
    std::scoped_lock lock(stageGraphMutex);
    VRViewWindow::Release(beforeLoad);
}
void ReleaseVRViewForScene() {
    // Scene callbacks do not race the engine's offset writes on another thread.
    // The next player pass releases ownership before doing any native work.
    VRViewWindow::invalidation.fetch_add(1);
}
