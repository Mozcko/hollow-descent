// The app: start-up, the frame loop, screens, sounds and effects set-up, captures
#include "app/core/App.h"

#include "shaders/dungeon_sight_frag.h" // Built by mge_add_shaders (CMakeLists.txt)
#include "shaders/character_rim_frag.h"

namespace hd::app {

    HollowDescentApp::HollowDescentApp() : mge::Application(makeConfig()) {
        addModule<mge::PlatformModule>();
        addModule<mge::GpuModule>();
        addModule<mge::AudioModule>();
    }

    // Start-up, once: reads the debug variables (HD_*, see CLAUDE.md), loads the settings and the meta save,
    // creates the GPU renderers (meshes, particles, 2D UI, shadows, post-processing), loads the models and
    // animations, the camera, particles and sounds. Debug runs (demo, capture, showcase) start a run at once;
    // a normal start opens the title screen
    auto HollowDescentApp::onInit() -> bool {
#ifndef NDEBUG
        MGE_LOG_WARN("Game", "Debug build: several times slower; play the release preset (./build-release)");
#endif
        m_platform = getModule<mge::PlatformModule>();
        m_gpu = getModule<mge::GpuModule>();
        m_audio = getModule<mge::AudioModule>();
        if (!m_platform || !m_gpu) return false;
        useSourceAssetsIfNeeded();
        bindInput();
        m_bench = std::getenv("HD_BENCH") != nullptr;
        m_demo = std::getenv("HD_DEMO") != nullptr || m_bench;
        if (const char* capture = std::getenv("HD_CAPTURE")) m_capturePath = capture;
        if (const char* frame = std::getenv("HD_CAPTURE_FRAME")) m_captureFrame = std::atoi(frame);
        if (const char* depth = std::getenv("HD_DEPTH"))
            m_startDepth = std::clamp(std::atoi(depth), 1, hd::kFinalDepth);
        if (const char* race = std::getenv("HD_RACE")) m_look.race = Race(std::clamp(std::atoi(race), 0, 2));
        m_look.female = std::getenv("HD_FEMALE") != nullptr;
        if (const char* cls = std::getenv("HD_CLASS"))
            m_class = hd::PlayerClass(std::clamp(std::atoi(cls), 0, hd::kClassCount - 1));
        m_previewClass = m_class;
        m_showcase = std::getenv("HD_SHOWCASE") != nullptr;
        m_unlockAll = std::getenv("HD_UNLOCK") != nullptr;
        m_headless =
            m_showcase || m_demo || !m_capturePath.empty() || std::getenv("MGE_MAX_FRAMES") != nullptr;

        // The player's files (~/.local/share/hollow-descent/...): debug runs never read or write them
        m_saveFile = mge::userDataPath("hollow-descent", "hollow-descent") / "progress.sav";
        if (!m_headless) hd::Progress::load(m_saveFile, m_progress);
        m_settingsFile = m_saveFile.parent_path() / "settings.cfg";
        if (!m_headless) {
            startReports(m_saveFile.parent_path());
            m_settings.load(m_settingsFile);
            m_controlsFile = m_saveFile.parent_path() / "controls.cfg";
            loadControls(m_controlsFile);
        }
        if (const char* file = std::getenv("HD_SETTINGS"))
            m_settings.load(file);                                    // Debug: a copy, never saved
        if (std::getenv("HD_WINDOW")) m_settings.resolution = {0, 0}; // The debug size wins
        if (const char* v = std::getenv("HD_VISIBILITY")) m_settings.visibility = float(std::atof(v));

        mge::GpuDevice& device = m_gpu->device();
        const SDL_GPUTextureFormat format = m_gpu->swapchainFormat();
        m_post = std::make_unique<mge::PostProcess>(device, format);
        if (!m_post->valid()) m_post.reset();
        if (m_post) m_sightPass = m_post->addPass(mge::shaders::kDungeonSightFrag);
        if (m_post) m_rimPass = m_post->addPass(mge::shaders::kCharacterRimFrag, {mge::PostStage::Hdr, true});
        const SDL_GPUTextureFormat sceneFormat = m_post ? mge::PostProcess::kSceneFormat : format;
        m_renderer = std::make_unique<mge::MeshRenderer>(device, sceneFormat);
        m_particles = std::make_unique<mge::ParticleRenderer>(device, sceneFormat);
        m_ui2d = std::make_unique<mge::Renderer2D>(device, format);
        m_palette = std::make_unique<mge::JointPalette>(device);
        m_instances = std::make_unique<mge::InstanceBuffer>(device);
        m_shadowInstances = std::make_unique<mge::InstanceBuffer>(device);
        if (!m_renderer->valid() || !m_ui2d->valid() || !m_particles->valid() || !m_palette->valid() ||
            !m_instances->valid() || !m_shadowInstances->valid())
            return false;
        if (!m_skin.load(device)) {
            MGE_LOG_ERROR("HollowDescent", "Interface files missing (assets/fonts, assets/game/ui)");
            return false;
        }
        mge::ShadowSettings shadows;
        shadows.enabled = true;
        shadows.maxDistance = 35.0f;
        m_shadows = std::make_unique<mge::ShadowMap>(device, shadows);
        if (!m_shadows->valid()) m_shadows.reset();
        applyGraphics();

        if (!m_anims.load()) return false;
        if (!m_kit.load(device)) {
            MGE_LOG_ERROR("HollowDescent", "Dungeon models missing (assets/game/env)");
            return false;
        }
        m_boltMesh = device.uploadMesh(mge::primitives::uvSphere(0.22f, 12, 8, {0.6f, 0.4f, 1.0f, 1.0f}));
        m_playerBoltMesh =
            device.uploadMesh(mge::primitives::uvSphere(0.2f, 12, 8, {1.0f, 0.6f, 0.2f, 1.0f}));
        m_soulMesh = device.uploadMesh(mge::primitives::uvSphere(0.18f, 12, 8, {0.5f, 0.9f, 1.0f, 1.0f}));
        m_healMesh = device.uploadMesh(mge::primitives::uvSphere(0.2f, 12, 8, {1.0f, 0.25f, 0.25f, 1.0f}));

        mge::ThirdPersonCameraConfig cameraConfig;
        cameraConfig.distance = 5.5f;
        cameraConfig.pivotOffset = {0.0f, 2.0f, 0.0f};
        cameraConfig.sensitivity = m_settings.sensitivity;
        // The rooms have no ceiling: rather than crowd the hero against a wall, the camera looks down over it
        cameraConfig.obstructionLift = 40.0f;
        m_camera = mge::ThirdPersonCamera(cameraConfig, -90.0f, -18.0f);
        // The camera pulls in when a wall would come between it and the hero
        m_camera.setCollisionProbe([this](const glm::vec3& origin, const glm::vec3& direction,
                                          float maxDistance) -> std::optional<float> {
            if (!m_game) return std::nullopt;
            if (auto hit = m_game->dungeon().collider().raycast(mge::Ray(origin, direction), maxDistance))
                return hit->distance;
            return std::nullopt;
        });
        makeEmitters();
        makeSounds();

        if (m_headless) {
            newRun(m_class, std::max(0, hd::actOf(m_startDepth)));
            if (m_startDepth > 1 && m_game->depth() != m_startDepth) {
                m_game->startFloor(m_startDepth);
                buildFloor();
            }
            if (const char* curse = std::getenv("HD_CURSE")) m_game->setCurse(hd::Curse(std::atoi(curse)));
            if (const char* room = std::getenv("HD_ROOM")) // By the first room of that type (RoomType)
                for (const hd::Room& r : m_game->dungeon().rooms())
                    if (int(r.type) == std::atoi(room)) {
                        m_game->setPlayer(r.center() + glm::vec3(0.0f, 0.0f, 1.6f), glm::pi<float>());
                        break;
                    }
            if (const char* kind = std::getenv("HD_CHEST")) // By the first chest of that kind (ChestKind)
                for (const hd::Chest& c : m_game->chests())
                    if (int(c.kind) == std::atoi(kind)) {
                        m_game->setPlayer(c.position + glm::vec3(0.0f, 0.0f, 1.5f), glm::pi<float>());
                        break;
                    }
            if (const char* event = std::getenv("HD_EVENT")) // Before that thing to try, if the floor has it
                for (const hd::RoomEventSpawn& ev : m_game->dungeon().events())
                    if (int(ev.kind) == std::atoi(event))
                        m_game->setPlayer(ev.position + glm::vec3(0.0f, 0.0f, 1.3f), glm::pi<float>());
            if (const char* lesson = std::getenv("HD_LESSON")) // Before the tablet of that lesson
                for (const hd::TabletSpawn& tab : m_game->dungeon().tablets())
                    if (tab.lesson == std::atoi(lesson))
                        m_game->setPlayer(tab.position + glm::vec3(0.0f, 0.0f, 1.2f), glm::pi<float>());
            if (const char* screen = std::getenv("HD_SCREEN")) openScreen(std::atoi(screen));
        } else {
            openTitle();
            if (!m_progress.seenPrologue) startPrologue(Screen::Title);
        }
        return true;
    }

    // The engine calls this 60 times a second: gathers the player's input (stick relative to the camera,
    // lock-on direction) and advances the rules one step (Game::step), then handles the events it produced
    void HollowDescentApp::onFixedUpdate(float) {
        const Timed timed(m_perf.logicAcc);
        if (!m_game) return;
        snapshotPoses(); // Kept even when nothing steps, so a paused body doesn't wobble
        if (m_showcase) {
            if (!m_showcaseReady) setupShowcase();
            return; // Nothing moves: the models play their idle clips
        }
        if (m_screen == Screen::Game && m_game->choosingRelic()) openRelicChoice();
        if (m_screen != Screen::Game) return;
        hd::Input input = m_demo ? demoInput() : m_pending;
        if (!m_demo) {
            const glm::vec2 stick(m_platform->axis("MoveX"), m_platform->axis("MoveZ"));
            const glm::vec3 move = m_camera.right() * stick.x - m_camera.flatForward() * stick.y;
            input.move = glm::vec2(move.x, move.z);
            if (glm::length(input.move) > 1.0f) input.move = glm::normalize(input.move);
            input.block = m_platform->isActionDown("Block");
            input.heavyHeld = m_platform->isActionDown("Heavy") || m_triggerHeld;
        }
        if (m_lockedEnemy >= 0 && std::size_t(m_lockedEnemy) < m_game->enemies().size()) {
            const glm::vec3 to =
                m_game->enemies()[std::size_t(m_lockedEnemy)].position - m_game->player().position();
            input.lockOn = true;
            input.lockYaw = std::atan2(to.x, to.z);
        }
        m_pending = {};
        const int depthBefore = m_game->depth();
        m_game->step(input);
        measureSteps();
        m_benchGame += hd::Game::kStep;
        for (const hd::Bolt& b : m_game->bolts()) { // Per step, not per frame: the same trail at any FPS
            if (b.kind == hd::BoltKind::Magic) m_boltTrail.burst(2, b.position);
            if (b.kind == hd::BoltKind::Firebomb) m_embers.burst(1, b.position);
        }
        for (const hd::Event& e : m_game->events()) onEvent(e);
        m_game->events().clear();
        if (m_game->depth() != depthBefore) buildFloor();
        if (m_game->player().dead()) {
            m_deathTimer += hd::Game::kStep;
            if (m_deathTimer > 3.0f && m_screen == Screen::Game) {
                m_screen = Screen::Dead;
                m_platform->setCursorLocked(false);
                if (m_demo) newRun(m_class, 0);
            }
        }
        if (m_game->outcome() == hd::RunOutcome::Victory) {
            m_victoryTimer += hd::Game::kStep;
            if (m_victoryTimer > 4.0f && m_screen == Screen::Game) {
                m_screen = Screen::Victory;
                m_platform->setCursorLocked(false);
            }
        }
    }

    // Picks the music for the moment (title, exploring, boss) and crossfades to it
    void HollowDescentApp::updateMusic() {
        if (!m_audio) return;
        mge::SongId want = m_songExplore[0];
        if (m_game && m_screen != Screen::Title && m_screen != Screen::ClassSelect &&
            m_screen != Screen::Prologue) {
            const hd::Game& g = *m_game;
            const auto act = std::size_t(std::clamp(hd::actOf(g.depth()), 0, hd::kActs - 1));
            want = m_songExplore[act];
            if (g.bossIndex() >= 0) {
                const hd::Enemy& boss = g.enemies()[std::size_t(g.bossIndex())];
                if (!boss.alive())
                    want = mge::kInvalidSong;
                else if (g.bossFight())
                    want = m_songBoss[act];
            }
            if (g.player().dead() || g.outcome() == hd::RunOutcome::Victory) want = mge::kInvalidSong;
        }
        if (want == m_song) return;
        m_song = want;
        if (want == mge::kInvalidSong)
            m_audio->stopMusic(2.5f);
        else
            m_audio->playSong(want, 2.0f);
    }

    // Once per frame (any rate): menus and pause, button presses kept for the next fixed step, the camera,
    // health-bar animations, particles, and the characters' animation. `simDt` is 0 while paused, so the
    // world freezes under the menus
    void HollowDescentApp::onUpdate(float dt) {
        const Timed timed(m_perf.updateAcc);
        m_clock += dt;
        debugKeys();
        updateMusic();
        updateAmbience(dt);
        m_speech.update(dt, m_audio);
        m_bossSpeech.update(dt, m_audio);
        if (m_bossLineTimer > 0.0f) m_bossLineTimer = std::max(0.0f, m_bossLineTimer - dt);
        // Escape / Start: back out of the current screen
        if (m_rebinding < 0 && m_platform->wasActionPressed("Pause")) {
            if (m_screen == Screen::Game)
                m_screen = Screen::Pause;
            else if (m_screen == Screen::Pause || m_screen == Screen::Bonfire || m_screen == Screen::Forge ||
                     m_screen == Screen::Shop)
                m_screen = Screen::Game;
            else if (m_screen == Screen::Dialogue) {
                m_speech.clear();
                m_screen = m_dialogueReturn;
            } else if (m_screen == Screen::Codex)
                m_screen = m_codexFrom;
            else if (m_screen == Screen::Settings)
                closeSettings();
            else if (m_screen == Screen::ClassSelect && m_pickAct)
                m_pickAct = false;
            else if (m_screen == Screen::ClassSelect)
                openTitle();
            else if (m_screen == Screen::Prologue)
                endPrologue();
            else if (m_screen == Screen::Inventory)
                m_screen = m_inventoryFrom;
            m_platform->setCursorLocked(m_screen == Screen::Game && !m_headless);
        }
        if (m_screen == Screen::Game && m_game) {
            // Edge-triggered actions are latched until the next fixed step consumes them
            m_pending.light |= m_platform->wasActionPressed("Light");
            const bool trigger = m_platform->axis("HeavyTrigger") > 0.5f; // RT has no button binding
            m_pending.heavy |= m_platform->wasActionPressed("Heavy") || (trigger && !m_triggerHeld);
            m_triggerHeld = trigger;
            const bool left = m_platform->axis("SkillTrigger") > 0.5f; // Nor has LT
            m_pending.skill |= m_platform->wasActionPressed("Skill") || (left && !m_skillTriggerHeld);
            m_skillTriggerHeld = left;
            m_pending.roll |= m_platform->wasActionPressed("Roll");
            m_pending.interact |= m_platform->wasActionPressed("Interact");
            m_pending.flask |= m_platform->wasActionPressed("Flask");
            m_pending.swap |= m_platform->wasActionPressed("Swap");
            m_pending.item |= m_platform->wasActionPressed("Item");
            if (m_platform->wasActionPressed("LockOn")) toggleLockOn();
            if (m_platform->wasActionPressed("Map")) m_bigMap = !m_bigMap;
            if (m_platform->wasActionPressed("Inventory")) openInventory(Screen::Game);
        }
        updatePreview(dt);
        if (!m_game) {
            mge::TransformSystem::update(m_registry);
            return;
        }
        if (!m_showcase) updateLockOn(dt);

        mge::ThirdPersonCameraInput look;
        if (m_screen == Screen::Game) {
            const mge::Vec2f mouse = m_platform->input().mouseDelta();
            look.lookX = mouse.x + m_platform->axis("LookX") * 600.0f * dt;
            look.lookY = mouse.y + m_platform->axis("LookY") * 600.0f * dt;
            flickLockOn(mouse.x, m_platform->axis("LookX"), dt);
        }
        m_camera.config().sensitivity = m_settings.sensitivity;
        m_camera.config().invertY = m_settings.invertY;
        const bool paused =
            m_screen != Screen::Game && m_screen != Screen::Dead && m_screen != Screen::Victory;
        m_camera.update(paused ? 0.0f : dt, heroPose().position, look);

        // Effects that live in the world (particles, shakes, health-bar ghosts)
        const float simDt = paused && !m_backdrop ? 0.0f : dt;
        m_shake = std::max(0.0f, m_shake - dt * 3.0f);
        m_kick *= std::exp(-14.0f * time().unscaledDelta()); // Real time: it doesn't hang in slow motion
        for (DamageNumber& n : m_damageNumbers) n.age += dt;
        m_damageNumbers.erase(std::remove_if(m_damageNumbers.begin(), m_damageNumbers.end(),
                                             [](const DamageNumber& n) { return n.age > 0.9f; }),
                              m_damageNumbers.end());
        m_punch = std::max(0.0f, m_punch - time().unscaledDelta() * 5.0f);
        updateSlowMotion();
        m_playerGhost.update(m_game->player().health() / m_game->player().maxHealth(), dt);
        m_enemyGhosts.resize(m_game->enemies().size());
        for (std::size_t i = 0; i < m_enemyGhosts.size(); ++i) {
            const hd::Enemy& e = m_game->enemies()[i];
            m_enemyGhosts[i].update(e.alive() ? e.health / e.maxHealth : 0.0f, dt);
        }
        if (m_game->bossIndex() >= 0) {
            const hd::Enemy& boss = m_game->enemies()[std::size_t(m_game->bossIndex())];
            m_bossGhost.update(boss.health / boss.maxHealth, dt);
        }
        m_fade = std::max(0.0f, m_fade - dt * 1.2f);
        m_messageTimer = std::max(0.0f, m_messageTimer - dt);
        m_bannerTimer = std::max(0.0f, m_bannerTimer - dt);
        m_fire.update(simDt, m_game->dungeon().bonfire() + glm::vec3(0.0f, 0.2f, 0.0f));
        m_sparks.update(simDt);
        m_glint.update(simDt);
        m_blood.update(simDt);
        m_chips.update(simDt);
        m_wisps.update(simDt);
        m_dust.update(simDt);
        m_ring.update(simDt);
        m_boltTrail.update(simDt);
        m_emberTick += simDt;
        if (m_emberTick > 0.05f) {
            m_emberTick = 0.0f;
            for (const hd::Hazard& h : m_game->hazards())
                m_embers.burst(1, h.position + glm::vec3(0.0f, 0.1f, 0.0f));
        }
        m_embers.update(simDt);
        m_warn.update(simDt);
        const bool beacon = !m_game->bossAlive();
        if (beacon != m_beacon.emitting()) {
            if (beacon)
                m_beacon.play();
            else
                m_beacon.stop();
        }
        m_beacon.update(simDt, m_game->dungeon().trapdoor() + glm::vec3(0.0f, 0.1f, 0.0f));
        const glm::vec3 me = m_game->player().position();
        for (Torch& t : m_torches)
            if (glm::length(t.flame - me) < 26.0f) t.fire.update(simDt, t.flame);
        animate(simDt);
    }

    // Draws the frame (renderTo, AppRender.cpp), measures it for the HD_BENCH log, and saves the HD_CAPTURE
    // shot
    void HollowDescentApp::onRender() {
        const mge::GpuFrame* frame = m_gpu->frame();
        if (!frame) return;
        const auto start = std::chrono::steady_clock::now();
        renderTo(*frame->cmd, frame->swapchain, frame->width, frame->height);
        const auto end = std::chrono::steady_clock::now();
        m_perf.frame(std::chrono::duration<float, std::milli>(end - m_perf.lastFrame).count(),
                     std::chrono::duration<float, std::milli>(end - start).count(), frame->acquireMs);
        m_perf.lastFrame = end;
        updateAutoScale();
        // Every two seconds. The game's clock must keep up with the real one at any frame rate
        // (MGE_MAX_FPS=n)
        const float real = std::chrono::duration<float>(end - m_benchStart).count();
        if (m_bench && real >= 2.0f) {
            MGE_LOG_INFO("Bench", "game time ", m_benchGame, " s in ", real, " s");
            m_benchGame = 0.0f;
            m_benchStart = end;
            MGE_LOG_INFO("Bench", "fps ", int(1000.0f / std::max(m_perf.frameMs, 0.01f)), "  frame ",
                         m_perf.frameMs, " ms (worst ", m_perf.worstMs, ")  render cpu ", m_perf.cpuMs,
                         " ms  wait ", m_perf.waitMs, " ms  update ", m_perf.updateMs, " (logic ",
                         m_perf.logicMs, ", animate ", m_perf.animateMs, ") ms  draws ", m_perf.draws,
                         " + shadow ", m_perf.shadowDraws, "  cull ", m_perf.cullMs, " ms  tris ",
                         m_perf.triangles, "  culled ", m_perf.culled, "/", m_perf.queued,
                         "  characters hidden ", m_perf.hiddenActors);
        }
        if (!m_capturePath.empty() && time().frameCount() == std::uint64_t(m_captureFrame))
            capture(frame->width, frame->height);
    }

    // Automatic resolution: draws the world smaller while the frame rate stays under 60 (AutoScale)
    void HollowDescentApp::updateAutoScale() {
        // A cap under 60 is the player's choice, not a slow machine
        const bool capped = m_settings.maxFps > 0 && m_settings.maxFps < 60;
        if (m_autoScale.update(time().unscaledDelta(), m_settings.autoScale && !capped && !m_bench))
            applyGraphics();
    }

    // Saves and releases the GPU resources before the engine closes
    void HollowDescentApp::onShutdown() {
        clearFloor();
        for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
        m_player.destroy(m_registry);
        m_kit.clear();
        m_boltMesh = {};
        m_playerBoltMesh = {};
        m_soulMesh = {};
        m_healMesh = {};
        m_trailMesh = {};
        m_shadows.reset();
        m_instances.reset();
        m_shadowInstances.reset();
        m_palette.reset();
        m_particles.reset();
        m_ui2d.reset();
        m_skin = {};
        m_renderer.reset();
        m_post.reset();
    }

    // Window title, size, vsync and fixed rate, from the settings and the HD_WINDOW variable
    auto HollowDescentApp::makeConfig() -> mge::ApplicationConfig {
        mge::ApplicationConfig config;
#ifdef NDEBUG
        config.title = "Hollow Descent";
#else
        config.title = "Hollow Descent (debug build)";
#endif
        config.width = 1280;
        config.height = 720;
        if (const char* size = std::getenv("HD_WINDOW")) { // "WxH", to try the UI at other sizes
            int w = 0, h = 0;
            if (std::sscanf(size, "%dx%d", &w, &h) == 2 && w >= 320 && h >= 240) {
                config.width = w;
                config.height = h;
            }
        }
        config.tickRate = 1.0 / hd::Game::kStep;
        // The rules keep real time down to 4 FPS (the engine's longest frame, 0.25 s): a slow machine draws
        // fewer pictures of the same game, never a slower game
        config.maxFixedStepsPerFrame = 15;
        return config;
    }

    // Running from the build folder: read the assets straight from the source tree
    void HollowDescentApp::useSourceAssetsIfNeeded() {
        if (std::getenv("MGE_ASSET_DIR")) return;
        const std::filesystem::path exe = mge::executableDir();
        if (std::filesystem::is_directory(exe / "assets") || std::filesystem::is_directory(exe / "../assets"))
            return;
#ifdef HD_SOURCE_ASSET_DIR
        if (std::filesystem::is_directory(HD_SOURCE_ASSET_DIR)) mge::setAssetRoot(HD_SOURCE_ASSET_DIR);
#endif
    }

    // Particle effects: their colours, sizes, speeds and lifetimes
    void HollowDescentApp::makeEmitters() {
        m_fire = mge::ParticleEmitter(mge::particles::fire());
        m_sparks = mge::ParticleEmitter(mge::particles::sparks());
        mge::ParticleEmitterDesc glint = mge::particles::sparks();
        glint.speedMin = 0.2f;
        glint.speedMax = 0.8f;
        glint.gravity = {0.0f, 0.0f, 0.0f};
        glint.sizeMin = 0.25f;
        glint.sizeMax = 0.4f;
        glint.lifeMin = 0.15f;
        glint.lifeMax = 0.25f;
        glint.colorOverLife =
            mge::ParticleGradient::fade({1.0f, 0.95f, 0.6f, 1.0f}, {1.0f, 0.4f, 0.1f, 0.0f});
        m_glint = mge::ParticleEmitter(glint);
        // Blows throw drops off flesh, dull chips off stone, and slow wisps off spirits
        mge::ParticleEmitterDesc blood = mge::particles::sparks();
        blood.capacity = 256;
        blood.blend = mge::ParticleBlend::Alpha;
        blood.gravity = {0.0f, -14.0f, 0.0f};
        blood.sizeMin = 0.04f;
        blood.sizeMax = 0.09f;
        blood.lifeMin = 0.3f;
        blood.lifeMax = 0.55f;
        blood.colorOverLife =
            mge::ParticleGradient::fade({0.5f, 0.05f, 0.09f, 1.0f}, {0.2f, 0.02f, 0.05f, 0.0f});
        m_blood = mge::ParticleEmitter(blood);
        mge::ParticleEmitterDesc chips = blood;
        chips.sizeMin = 0.05f;
        chips.sizeMax = 0.11f;
        chips.colorOverLife =
            mge::ParticleGradient::fade({0.62f, 0.58f, 0.52f, 1.0f}, {0.35f, 0.32f, 0.3f, 0.0f});
        m_chips = mge::ParticleEmitter(chips);
        mge::ParticleEmitterDesc wisps = mge::particles::sparks();
        wisps.capacity = 256;
        wisps.gravity = {0.0f, 1.6f, 0.0f};
        wisps.speedMin = 0.8f;
        wisps.speedMax = 2.6f;
        wisps.sizeMin = 0.08f;
        wisps.sizeMax = 0.2f;
        wisps.lifeMin = 0.35f;
        wisps.lifeMax = 0.7f;
        wisps.colorOverLife =
            mge::ParticleGradient::fade({0.55f, 0.75f, 1.0f, 0.9f}, {0.35f, 0.2f, 0.8f, 0.0f});
        m_wisps = mge::ParticleEmitter(wisps);
        mge::ParticleEmitterDesc trail = mge::particles::sparks();
        trail.rate = 0.0f;
        trail.gravity = {0.0f, 0.5f, 0.0f};
        trail.colorOverLife = mge::ParticleGradient::fade({0.7f, 0.5f, 1.0f, 1.0f}, {0.3f, 0.1f, 0.8f, 0.0f});
        m_boltTrail = mge::ParticleEmitter(trail);
        mge::ParticleEmitterDesc dust = mge::particles::smoke();
        dust.rate = 0.0f;
        dust.colorOverLife =
            mge::ParticleGradient::fade({0.55f, 0.5f, 0.44f, 0.22f}, {0.4f, 0.36f, 0.32f, 0.0f});
        dust.sizeMin = 0.25f;
        dust.sizeMax = 0.5f;
        m_dust = mge::ParticleEmitter(dust);
        mge::ParticleEmitterDesc embers = mge::particles::fire();
        embers.rate = 0.0f;
        embers.radius = 0.5f;
        embers.sizeMin = 0.2f;
        embers.sizeMax = 0.35f;
        embers.capacity = 512;
        m_embers = mge::ParticleEmitter(embers);
        // The ring on the ground that warns of an area attack: embers that lie still
        mge::ParticleEmitterDesc warn = mge::particles::fire();
        warn.rate = 0.0f;
        warn.radius = 0.02f;
        warn.speedMin = 0.0f;
        warn.speedMax = 0.15f;
        warn.gravity = {0.0f, 0.0f, 0.0f};
        warn.lifeMin = 0.25f;
        warn.lifeMax = 0.4f;
        warn.sizeMin = 0.14f;
        warn.sizeMax = 0.22f;
        warn.capacity = 1024;
        warn.colorOverLife =
            mge::ParticleGradient::fade({1.0f, 0.36f, 0.1f, 0.95f}, {0.8f, 0.08f, 0.04f, 0.0f});
        m_warn = mge::ParticleEmitter(warn);
        mge::ParticleEmitterDesc ring = mge::particles::explosion();
        ring.gravity = {0.0f, 0.0f, 0.0f};
        ring.capacity = 512;
        m_ring = mge::ParticleEmitter(ring);
        mge::ParticleEmitterDesc beacon = mge::particles::fire();
        beacon.rate = 40.0f;
        beacon.radius = 1.2f;
        beacon.speedMin = 2.0f;
        beacon.speedMax = 4.0f;
        beacon.lifeMin = 1.2f;
        beacon.lifeMax = 2.0f;
        beacon.colorOverLife =
            mge::ParticleGradient::fade({0.5f, 0.9f, 1.0f, 0.9f}, {0.2f, 0.4f, 1.0f, 0.0f});
        m_beacon = mge::ParticleEmitter(beacon);
        m_beacon.stop();
    }

    // Sounds: recorded takes (sfx_*.wav, written by assets-src/custom/sfx_kit.py) and synthesised presets.
    // Change a sound here
    void HollowDescentApp::makeSounds() {
        if (!m_audio) return;
        for (int act = 0; act < hd::kActs; ++act) {
            m_songExplore[std::size_t(act)] = m_audio->addSong(hd::music::explore(act));
            m_songBoss[std::size_t(act)] = m_audio->addSong(hd::music::boss(act));
        }
        applyAudio();
        // Our own takes (assets-src/custom/sfx_kit.py); the engine's synth presets only if a file is missing
        namespace sfx = mge::sfx;
        m_sndSwing = loadTakes("swing", sfx::mutate(sfx::click(), 0.4f, 7));
        m_sndSwingHeavy = loadTakes("swing_heavy", sfx::mutate(sfx::click(), 0.4f, 9));
        m_sndHit = loadTakes("hit", sfx::hurt(3));
        m_sndHitShell = loadTakes("hit_shell", sfx::hurt(4));
        m_sndHitMetal = loadTakes("hit_metal", sfx::hurt(5));
        m_sndHitSpirit = loadTakes("hit_spirit", sfx::hurt(6));
        m_sndCharged = loadTakes("charged", sfx::powerUp(4));
        m_sndBloodBurst = loadTakes("blood_burst", sfx::explosion(3));
        m_sndShatter = loadTakes("shatter", sfx::explosion(4));
        m_sndSteam = loadTakes("steam", sfx::explosion(6));
        m_sndCrit = loadTakes("crit", sfx::mutate(sfx::explosion(17), 0.3f, 2));
        m_sndPlayerHit = loadTakes("player_hit", sfx::explosion(5));
        m_sndBlock = loadTakes("block", sfx::mutate(sfx::hurt(8), 0.5f, 2));
        m_sndParry = loadTakes("parry", sfx::mutate(sfx::coin(21), 0.3f, 6));
        m_sndGuardBreak = loadTakes("guard_break", sfx::explosion(5));
        m_sndRoll = loadTakes("roll", sfx::jump(6));
        m_sndTell = loadTakes("tell", sfx::mutate(sfx::click(3), 0.7f, 8));
        m_sndKill = loadTakes("kill", sfx::coin(4));
        m_sndCast = loadTakes("cast", sfx::mutate(sfx::powerUp(9), 0.6f, 3));
        m_sndBoom = loadTakes("boom", sfx::explosion(9));
        m_sndSouls = loadTakes("souls", sfx::coin(4));
        m_sndPickup = loadTakes("pickup", sfx::coin(11));
        m_sndDrink = loadTakes("drink", sfx::mutate(sfx::coin(11), 0.5f, 4));
        m_sndRest = loadTakes("rest", sfx::powerUp(2));
        m_sndRelic = loadTakes("relic", sfx::powerUp(2));
        m_sndBuy = loadTakes("buy", sfx::coin(4));
        m_sndForge = loadTakes("forge", sfx::explosion(9));
        m_sndChest = loadTakes("chest", sfx::powerUp(5));
        m_sndGate = loadTakes("gate", sfx::mutate(sfx::explosion(31), 0.6f, 5));
        m_sndPropBreak = loadTakes("prop_break", sfx::hurt(8));
        m_sndEquip = loadTakes("equip", sfx::click(1));
        m_sndSecondWind = loadTakes("second_wind", sfx::powerUp(2));
        m_sndClick = loadTakes("click", sfx::click(1), mge::AudioBus::Ui);
        static constexpr const char* kSurfaces[] = {"stone", "earth", "wood", "metal", "crystal"};
        for (std::size_t s = 0; s < m_sndStep.size(); ++s)
            m_sndStep[s] = loadTakes(std::string("step_") + kSurfaces[s], sfx::click(3));
        m_sndStepMail = loadTakes("step_mail", sfx::click(4));
        for (int act = 0; act < hd::kActs; ++act)
            m_sndAmbBed[std::size_t(act)] = loadTakes("amb_a" + std::to_string(act + 1), sfx::click(5));
        m_sndAmbDrip = loadTakes("amb_drip", sfx::click(6));
        m_sndAmbCreak = loadTakes("amb_creak", sfx::click(6));
        m_sndAmbClang = loadTakes("amb_clang", sfx::click(6));
        m_sndAmbHiss = loadTakes("amb_hiss", sfx::click(6));
        m_sndAmbChime = loadTakes("amb_chime", sfx::click(6));
        m_sndAmbStones = loadTakes("amb_stones", sfx::click(6));
        static constexpr const char* kFamilies[] = {"beast", "spirit", "construct"};
        for (std::size_t f = 0; f < m_crtVoices.size(); ++f) {
            const std::string family = kFamilies[f];
            m_crtVoices[f] = {loadTakes(family + "_alert", sfx::click(7)),
                              loadTakes(family + "_hurt", sfx::click(8)),
                              loadTakes(family + "_idle", sfx::click(9))};
        }
        m_sndCrtStepHeavy = loadTakes("crt_step_heavy", sfx::click(3));
        m_sndCrtStepLight = loadTakes("crt_step_light", sfx::click(3));
        setRoomReverb(0);
    }

    // Starts a run: a new Game with a fresh seed, the hero's model for its race and gear, the first floor
    void HollowDescentApp::newRun(hd::PlayerClass playerClass, int startAct) {
        m_backdrop = false;
        m_playerGhost = {};
        m_slowTimer = 0.0f;
        m_playerFlash = 0.0f;
        m_playerLastHealth = -1.0f; // No previous health yet: the first frame is not a blow
        m_class = playerClass;
        if (const char* level = std::getenv("HD_DESCENT"))
            m_descent = std::clamp(std::atoi(level), 0, hd::kDescentLevels);
        std::uint32_t seed = m_chosenSeed.value_or(m_progress.nextRunSeed());
        m_seedCopied = false;
        if (const char* forced = std::getenv("HD_SEED"))
            seed = std::uint32_t(std::strtoul(forced, nullptr, 10));
        ++m_progress.runs;
        saveProgress();
        m_game = std::make_unique<hd::Game>(seed, hd::RunConfig{playerClass, startAct, m_look.race, m_descent,
                                                                m_settings.lessons && !m_demo});
        if (const char* weapon = std::getenv("HD_WEAPON"))
            m_game->giveWeapon(hd::WeaponId(std::clamp(std::atoi(weapon), 0, hd::kWeaponCount - 1)));
        if (const char* set =
                std::getenv("HD_ARMOR")) // Every slot from one set (0..kArmorSetCount-1; -1 none)
            for (int s = 0; s < hd::kArmorSlotCount; ++s)
                m_game->setArmor(hd::ArmorSlot(s),
                                 std::atoi(set) < 0
                                     ? hd::ArmorId::Count
                                     : hd::armorPiece(hd::ArmorSlot(s),
                                                      std::clamp(std::atoi(set), 0,
                                                                 hd::ArmorSlot(s) == hd::ArmorSlot::Shield
                                                                     ? hd::kShieldCount - 1
                                                                     : hd::kArmorSetCount - 1)));
        if (const char* souls = std::getenv("HD_SOULS")) m_game->setSouls(std::atoi(souls));
        if (const char* items = std::getenv("HD_ITEMS")) // n of every consumable
            for (int i = 0; i < hd::kConsumableCount; ++i)
                m_game->giveConsumable(hd::Consumable(i), std::atoi(items));
        if (const char* relics = std::getenv("HD_RELICS")) // n copies of every relic but the cursed ones
            for (int i = 0; i < hd::kRelicCount; ++i)
                for (int n = 0; n < std::atoi(relics); ++n)
                    if (hd::relicInfo(hd::Relic(i)).rarity <= hd::Rarity::Rare)
                        m_game->giveRelic(hd::Relic(i)); // Debug
        m_deathTimer = 0.0f;
        m_victoryTimer = 0.0f;
        m_lockedEnemy = -1;
        m_camera.clearLockOn();
        respawnPlayer();
        buildFloor();
        m_screen = Screen::Game;
        m_platform->setCursorLocked(!m_headless);
    }

    // The title screen, over a floor of its own: the hero stands by the bonfire and nothing moves but the
    // fire. The camera looks from where there is the most room
    void HollowDescentApp::openTitle() {
        m_screen = Screen::Title;
        m_platform->setCursorLocked(false);
        if (m_backdrop) return;
        m_lockedEnemy = -1;
        m_camera.clearLockOn();
        m_game = std::make_unique<hd::Game>(std::uint32_t(m_progress.runs) + 7u,
                                            hd::RunConfig{m_class, 0, m_look.race});
        m_backdrop = true;
        const hd::Dungeon& d = m_game->dungeon();
        const glm::vec3 fire = d.bonfire();
        float best = -1.0f;
        for (int i = 0; i < 24; ++i) {
            const float yaw = glm::two_pi<float>() * float(i) / 24.0f;
            const glm::vec3 out(std::sin(yaw), 0.0f, std::cos(yaw));
            const auto wall = d.collider().raycast(mge::Ray(fire + glm::vec3(0.0f, 1.7f, 0.0f), out), 7.0f);
            const float room = wall ? wall->distance : 7.0f;
            if (room > best) {
                best = room;
                m_titleYaw = yaw;
            }
        }
        m_titleDistance = std::clamp(best - 0.8f, 2.5f, 5.5f);
        const glm::vec3 out(std::sin(m_titleYaw), 0.0f, std::cos(m_titleYaw));
        const glm::vec3 right(out.z, 0.0f, -out.x);
        const glm::vec3 stand = right * 1.2f - out * 0.5f;
        m_game->setPlayer(fire + stand, std::atan2(-stand.x, -stand.z));
        respawnPlayer();
        buildFloor();
        m_bannerTimer = m_messageTimer = m_fade = 0.0f;
    }

    // Writes the meta save (unlocks only: this is a roguelike, no power carries over)
    void HollowDescentApp::saveProgress() {
        if (!m_headless) m_progress.save(m_saveFile);
    }

    // The story screens shown before the first run; `then` is where they lead
    void HollowDescentApp::startPrologue(Screen then) {
        m_prologueBlock = 0;
        m_prologueStart = m_clock;
        m_prologueThen = then;
        m_speech.start(std::string(hd::lore::kPrologue[0]), VoiceProfile::Narrator);
        m_screen = Screen::Prologue;
    }

    void HollowDescentApp::endPrologue() {
        m_speech.clear();
        if (!m_progress.seenPrologue) {
            m_progress.seenPrologue = true;
            saveProgress();
        }
        m_screen = m_prologueThen;
        if (m_screen == Screen::ClassSelect) m_pickAct = false;
    }

    // Slows the game's time for a moment (boss kills, a death)
    void HollowDescentApp::slowMotion(float scale, float seconds) {
        if (m_slowTimer <= 0.0f || scale <= m_slowScale) m_slowScale = scale;
        m_slowTimer = std::max(m_slowTimer, seconds);
    }

    void HollowDescentApp::updateSlowMotion() {
        m_slowTimer = std::max(0.0f, m_slowTimer - time().unscaledDelta());
        // Ease back to full speed over the last 0.15 s
        const float ease = std::clamp(m_slowTimer / 0.15f, 0.0f, 1.0f);
        const bool paused =
            m_screen != Screen::Game && m_screen != Screen::Dead && m_screen != Screen::Victory;
        time().setTimeScale(paused || m_slowTimer <= 0.0f ? 1.0f : 1.0f + (m_slowScale - 1.0f) * ease);
    }

    // How many acts can be chosen as a start (from the meta save)
    auto HollowDescentApp::actsUnlocked() const -> int {
        return m_unlockAll ? hd::kStartingActs : m_progress.actsUnlocked;
    }

    // Jumps to a menu (HD_SCREEN), with whatever it needs set up, for testing the UI
    void HollowDescentApp::openScreen(int screen) {
        const auto s = Screen(std::clamp(screen, 0, int(Screen::Codex)));
        if (s == Screen::Title) {
            openTitle();
            return;
        }
        if (s == Screen::Shop) { // The floor's altar, or else its Peddler
            const hd::Dungeon& d = m_game->dungeon();
            if (!d.hasAltar() && !d.hasMerchant()) return;
            openShop(d.hasAltar() ? hd::Shop::Altar : hd::Shop::Merchant);
            m_game->setPlayer(d.hasAltar() ? d.altar() : d.merchant() + glm::vec3(0.0f, 0.0f, 1.4f),
                              glm::pi<float>());
            m_camera.snap(m_game->player().position());
        }
        if (s == Screen::Relic) {
            if (m_game->chests().empty()) return;
            m_game->setPlayer(m_game->chests()[0].position + glm::vec3(1.2f, 0.0f, 0.0f), 0.0f);
            hd::Input open;
            open.interact = true;
            m_game->step(open);
            m_game->events().clear();
            if (!m_game->choosingRelic()) return;
            m_camera.snap(m_game->player().position());
        }
        m_screen = s;
    }

    // The rules queued a relic choice: show it
    void HollowDescentApp::openRelicChoice() {
        if (m_demo) {
            m_bot.manage(*m_game);
            return;
        }
        m_screen = Screen::Relic;
        m_platform->setCursorLocked(false);
    }

    // Back to playing from a menu
    void HollowDescentApp::resume() {
        m_screen = Screen::Game;
        m_platform->setCursorLocked(!m_headless);
    }

    // HD_CAPTURE: saves this frame as a PNG and quits
    void HollowDescentApp::capture(std::uint32_t width, std::uint32_t height) {
        mge::GpuDevice& device = m_gpu->device();
        const SDL_GPUTextureFormat format = m_gpu->swapchainFormat();
        mge::GpuTexture target = device.createRenderTarget(width, height, format);
        mge::CommandBuffer cmd = device.acquireCommandBuffer();
        renderTo(cmd, target.get(), width, height);
        cmd.submitAndWait();
        std::vector<std::uint8_t> pixels = device.downloadTexture(target, width, height);
        mge::Image image(width, height);
        const bool bgra = format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ||
                          format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
        for (std::uint32_t y = 0; y < height; ++y)
            for (std::uint32_t x = 0; x < width; ++x) {
                const std::uint8_t* p = &pixels[(std::size_t(y) * width + x) * 4];
                image.set(int(x), int(y),
                          {p[bgra ? 2 : 0] / 255.0f, p[1] / 255.0f, p[bgra ? 0 : 2] / 255.0f, 1.0f});
            }
        mge::writePng(image, m_capturePath);
        MGE_LOG_INFO("HollowDescent", "Captured ", m_capturePath);
        requestStop();
    }

} // namespace hd::app
