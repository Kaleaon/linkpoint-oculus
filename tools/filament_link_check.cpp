// filament_link_check.cpp — M19.23/M19.24: the harness's
// Filament reference, isolated in its own translation unit.
//
// Referencing XrFilamentEngine is what makes the
// Filament-linked build actually link Filament: without a
// reference the linker discards filament_engine.o from the
// static core and its undefined Filament symbols never
// surface (the first green filament-windows run produced
// an artifact the same size as the unlinked build).
//
// It cannot live in probe_harness.cpp: filament_engine.h
// pulls in the Vulkan Win32 headers, which pull in
// windows.h, whose `small` macro (rpcndr.h) breaks every
// harness variable named `small` under MSVC. Construction
// and destruction only — Engine creation needs a Vulkan
// device and runtime the CI runner lacks.
#include "linkpoint_oculus/filament_engine.h"
#include "linkpoint_oculus/filament_scene.h"

#if defined(LINKPOINT_OCULUS_HAVE_FILAMENT)

#include <string>

namespace lpoculus {

bool filament_link_check(std::string* destroy_blocker) {
    XrFilamentEngine engine;
    if (engine.engine() != nullptr ||
        engine.swapchain(0) != nullptr ||
        engine.swapchain(1) != nullptr) {
        return false;
    }
    // M19.24: same for the scene wrapper — referencing
    // XrFilamentScene keeps filament_scene.o (and its
    // Renderer/View/Skybox symbols) in the linked build.
    XrFilamentScene scene;
    if (scene.live()) return false;
    const FilamentSceneDecision scene_refused =
        scene.destroy(engine);
    if (scene_refused.ok() || scene_refused.blockers.empty() ||
        scene_refused.blockers[0].find(
            "no Filament scene to destroy") ==
            std::string::npos) {
        return false;
    }
    // M19.25: per-frame forwarding on an empty Engine
    // refuses by name (no live swapchain), flush with no
    // Engine is false, abort without a scene refused —
    // referencing these keeps the frame leg's wrapper
    // calls linked.
    if (engine.set_shell_acquired(0, 0).ok() ||
        engine.withdraw_shell_acquired(0).ok() ||
        engine.depth_created() ||
        engine.flush_and_wait(0) || engine.image_pending() ||
        engine.presents(0) != 0 ||
        engine.consume_finished_drawing_semaphore(0) !=
            nullptr ||
        scene.abort_frame().ok()) {
        return false;
    }
    const FilamentEngineDecision refused = engine.destroy();
    if (destroy_blocker != nullptr) {
        *destroy_blocker =
            refused.blockers.empty() ? "" : refused.blockers[0];
    }
    return !refused.ok() && engine.engine() == nullptr;
}

}  // namespace lpoculus

#endif  // LINKPOINT_OCULUS_HAVE_FILAMENT
