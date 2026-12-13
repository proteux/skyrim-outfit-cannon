#include "Debug.h"
#include "Version.h"
#include "game/Assignments.h"
#include "game/BodySync.h"
#include "game/PapyrusNatives.h"
#include "game/PreviewStage.h"
#include "game/Session.h"
#include "game/Task.h"
#include "ui/App.h"

namespace {
    void InitLogging() {
        auto dir = SKSE::log::log_directory();
        if (!dir) {
            return;
        }
        try {
            auto path = *dir / "OutfitCannon.log";
            auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path.string(), true);
            auto log = std::make_shared<spdlog::logger>("global", std::move(sink));
#if OC_DEBUG_ENABLED
            log->set_level(spdlog::level::debug);
            log->flush_on(spdlog::level::debug);
#else
            log->set_level(spdlog::level::info);
            log->flush_on(spdlog::level::info);
#endif
            log->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");
            spdlog::set_default_logger(std::move(log));
        } catch (...) {
        }
    }

    void __stdcall RenderSection() { outfitcannon::ui::App::Get().DrawSection(); }
    void __stdcall RenderWindow() { outfitcannon::ui::App::Get().DrawWindow(); }

    void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType type) {
        static std::atomic<int> last{ -1 };
        if (type != SKSEMenuFramework::Model::kOpenMenu && type != SKSEMenuFramework::Model::kCloseMenu) {
            return;
        }
        if (last.exchange(type) == type) {
            return;
        }
        outfitcannon::game::RunOnGame([type] {
            auto& app = outfitcannon::ui::App::Get();
            if (type == SKSEMenuFramework::Model::kOpenMenu) {
                app.OnMenuOpen();
            } else {
                app.OnMenuClose();
            }
        });
    }

    void RegisterMenu() {
        if (!SKSEMenuFramework::IsInstalled()) {
            logger::error("SKSE Menu Framework is not installed");
            return;
        }
        SKSEMenuFramework::SetSection("Outfit Cannon");
        SKSEMenuFramework::AddSectionItem("Composer", RenderSection);
        // Don't pause: clone has AI off; running time lets 3D attach and equip meshes update.
        auto* window = SKSEMenuFramework::AddWindow(RenderWindow, false);
        outfitcannon::ui::App::Get().SetWindow(window);
        SKSEMenuFramework::AddEvent(OnMenuEvent, 0.0f);
        logger::info("Registered with SKSE Menu Framework {}", SKSEMenuFramework::GetMenuFrameworkVersion());
    }

    void OnMessage(SKSE::MessagingInterface::Message* msg) {
        switch (msg->type) {
        case SKSE::MessagingInterface::kPostLoad:
            RegisterMenu();
            break;
        case SKSE::MessagingInterface::kPostPostLoad:
            // After every plugin's PostLoad — OutfitCannon loads before skee64, so PostLoad is too early.
            outfitcannon::game::InitBodySync();
            outfitcannon::game::InitBodySyncPostPostLoad();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            logger::info("Game data loaded");
            outfitcannon::game::Assignments::Get().RegisterEvents();
            try {
                outfitcannon::ui::App::Get().Init();
                outfitcannon::game::PreviewStage::Get().StartOrphanPump();
            } catch (const std::exception& e) {
                logger::critical("Outfit Cannon failed to start: {}", e.what());
            }
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            outfitcannon::ui::App::Get().OnGameLoaded();
            if (msg->type == SKSE::MessagingInterface::kNewGame) {
                outfitcannon::game::Assignments::Get().OnNewGame();
            } else {
                outfitcannon::game::Assignments::Get().OnGameLoaded(outfitcannon::ui::GameDataDir());
            }
            outfitcannon::game::PreviewStage::Get().StartOrphanPump();
            break;
        case SKSE::MessagingInterface::kSaveGame:
            outfitcannon::game::RunOnGame([] { outfitcannon::game::Session::Get().OnSaveGame(); });
            break;
        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    InitLogging();
    logger::info("Outfit Cannon {} starting{}", outfitcannon::kVersion,
                 OC_DEBUG_ENABLED ? " (debug logging ON)" : "");
    // By default Init replaces our logger with an info-level one, which drops every [debug] line.
    SKSE::Init(skse, {.log = false});
    if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
        logger::error("Could not register for SKSE messages");
        return false;
    }
    outfitcannon::game::RegisterPapyrus();
    outfitcannon::game::Assignments::Get().RegisterSerialization();
    return true;
}
