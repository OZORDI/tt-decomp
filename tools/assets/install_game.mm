/**
 * install_game.mm — installs the game without its window, for tests and developers
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Built by the target install_game:
 *   TT_DATA_PATH=FOLDER install_game DISC_IMAGE_OR_FOLDER    installs, or goes on
 *   TT_DATA_PATH=FOLDER install_game                         compiles the shaders again if needed, and reads the folder "Mods"
 */
#include "installer/asset_converter.hpp"
#include "installer/mods.hpp"
#include "platform/apple/install_setup.hpp"
#include "platform/apple/metal_objects.hpp"

#include <csignal>
#include <cstdio>

namespace {

std::atomic<bool> s_isStopped{false};

const char* const kStateNames[] = {"nothing", "unfinished", "outdated", "needs shaders", "ready"};
const char* const kStepNames[] = {"archives", "sounds", "movies", "shaders", "finish", "mods"};

}  // namespace

/** In the game it belongs to the renderer. */
id<MTLDevice> metal::GetDevice() {
    static id<MTLDevice> const s_device = MTLCreateSystemDefaultDevice();
    return s_device;
}

int main(int argc, char** argv) {
    std::signal(SIGINT, [](int) { s_isStopped = true; });
    const installer::InstallPlace place = installSetup_GetPlace();
    if (place.m_root.empty()) {
        std::fprintf(stderr, "Name the folder in TT_DATA_PATH.\n");
        return 2;
    }
    const installer::InstallTools tools = installSetup_GetTools();
    installer::InstallOptions options;
    options.m_pStop = &s_isStopped;
    options.m_progress = [step = -1](const installer::InstallProgress& progress) mutable {
        if (step != static_cast<int>(progress.m_step) || progress.m_count == progress.m_total) {
            step = static_cast<int>(progress.m_step);
            std::printf("%5.1f%% %s %zu/%zu\n", 100.0 * progress.m_done, kStepNames[step], progress.m_count, progress.m_total);
            std::fflush(stdout);
        }
    };
    try {
        installer::InstallState state = installSetup_GetState(place);
        std::printf("state: %s\n", kStateNames[static_cast<int>(state)]);
        if (argc > 1) {
            const installer::GameSource source = installer::GameSource::Open(argv[1]);
            const installer::GameCheck check = installer::CheckGame(source);
            if (check.m_result != installer::CheckResult::kRight) {
                std::fprintf(stderr, "%s cannot be used (%d): %s\n", argv[1], static_cast<int>(check.m_result), check.m_detail.c_str());
                return 1;
            }
            installSetup_PrepareFolders(place);
            installer::Install(source, place, tools, options);
        } else if (state == installer::InstallState::kNeedsShaders) {
            installer::InstallShaders(place, tools, options);
        }
        state = installSetup_GetState(place);
        std::printf("state: %s, %.2f GB\n", kStateNames[static_cast<int>(state)], static_cast<double>(installer::GetInstalledSize(place)) / 1e9);
        if (state == installer::InstallState::kReady) {
            installer::MakeModsFolder(place);
            if (installer::NeedModsUpdate(place)) {
                const installer::ModsReport report = installer::UpdateMods(place, tools, options);
                std::printf("mods: %zu files are used\n", report.m_used);
                for (const std::string& problem : report.m_problems) {
                    std::printf("mods: %s\n", problem.c_str());
                }
            }
        }
    } catch (const installer::Stopped&) {
        std::printf("stopped\n");
        return 3;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
