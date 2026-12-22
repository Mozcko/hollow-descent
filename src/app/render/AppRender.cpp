// Rendering: lights, the 3D pass, culling, models drawn every frame, the class-screen preview
#include "app/core/App.h"

namespace hd::app {

    // The scene's light: sun direction and colour, ambient and fog, per stratum (deeper is darker and colder)
    auto HollowDescentApp::lighting() const -> mge::Lighting {
        const int act = hd::actOf(m_game->depth());
        mge::Lighting l;
        l.sunDirection = glm::normalize(glm::vec3(-0.35f, -1.0f, -0.45f));
        static const glm::vec3 sun[hd::kActs] = {
            {0.32f, 0.36f, 0.5f}, {0.25f, 0.4f, 0.38f}, {0.45f, 0.25f, 0.22f}, {0.5f, 0.4f, 0.18f}};
        static const glm::vec3 fog[hd::kActs] = {{0.02f, 0.02f, 0.035f},
                                                 {0.015f, 0.03f, 0.03f},
                                                 {0.035f, 0.012f, 0.012f},
                                                 {0.03f, 0.022f, 0.006f}};
        l.sunColor = sun[act];
        l.skyAmbient = glm::vec3(0.2f, 0.21f, 0.28f);
        l.groundAmbient = glm::vec3(0.1f, 0.08f, 0.07f);
        l.fog = true;
        l.fogColor = fog[act];
        l.fogStart = 10.0f;
        l.fogEnd = 38.0f;
        return l;
    }

    // The hero preview on the class / inventory screens: which model to show and its idle animation
    void HollowDescentApp::updatePreview(float dt) {
        const bool classPreview = m_screen == Screen::ClassSelect && !m_pickAct;
        const bool invPreview = m_screen == Screen::Inventory && m_game != nullptr;
        const bool show = classPreview || invPreview;
        const hd::PlayerClass pClass = invPreview ? m_game->player().playerClass() : m_previewClass;
        const WornArmor armor = invPreview ? wornArmor() : hd::classDef(m_previewClass).armor;
        const hd::WeaponId weapon =
            invPreview ? m_game->player().weapon() : hd::classDef(m_previewClass).weapon;
        const hd::ArmorId shield =
            invPreview ? (m_game->player().canBlock() ? m_game->player().armor(hd::ArmorSlot::Shield)
                                                      : hd::ArmorId::Count)
                       : (hd::weaponDef(weapon).grip == hd::Grip::OneHanded
                              ? armor[std::size_t(hd::ArmorSlot::Shield)]
                              : hd::ArmorId::Count);
        const PreviewKey key{show ? int(pClass) : -1, m_look.race, m_look.female, armor, weapon};
        if (!(key == m_previewKey)) {
            m_preview.destroy(m_registry);
            m_previewKey = key;
            if (key.playerClass >= 0) {
                std::vector<hd::Attachment> gear; // Destroyed with the actor
                spawnHero(m_preview, pClass, m_look, armor);
                attachGear(m_preview, weapon, shield, gear);
            }
        }
        if (key.playerClass < 0) return;
        const bool magic = hd::weaponDef(weapon).grip == hd::Grip::Magic;
        int idle = m_preview.clip(magic ? "Spell_Simple_Idle_Loop" : "Sword_Idle");
        if (idle < 0) idle = m_preview.clip("Idle_Loop");
        float yaw = std::sin(m_clock * 0.45f) * 1.1f;
        // HD_POSE=clip:seconds (debug): the preview frozen at that moment of a clip, side on, to check our
        // clips with the real gear
        const char* debugPose = std::getenv("HD_POSE");
        const std::string spec = debugPose ? debugPose : "";
        const int posed = spec.empty() ? -1 : m_preview.clip(spec.substr(0, spec.find(':')));
        if (posed >= 0) {
            static hd::Attachment debugFlask; // The drink is checked with the flask in hand
            if (spec.rfind("HD_Drink", 0) == 0 && debugFlask.empty())
                debugFlask =
                    m_preview.attach(m_registry, m_kit.model("prop_hand_flask"), "hand_l", flaskGrip());
            const std::size_t colon = spec.find(':');
            m_preview.play(posed,
                           colon == std::string::npos ? 0.0f : float(std::atof(spec.c_str() + colon + 1)),
                           false, 0.0f);
            const char* poseYaw = std::getenv("HD_POSE_YAW"); // Degrees: 0 faces the camera, 90 its left side
            yaw = glm::radians(poseYaw ? float(std::atof(poseYaw)) : -90.0f);
        } else {
            m_preview.play(idle, m_clock, true, 0.2f);
        }
        m_preview.update(m_registry, dt, kPreviewSpot, yaw, raceBuild(m_look.race));
    }

    // Draws that preview (the hero alone, beside the menu) instead of the dungeon
    void HollowDescentApp::renderPreview(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                                         std::uint32_t height) {
        SDL_GPUTexture* scene = target;
        std::uint32_t sceneW = width, sceneH = height;
        if (m_post) {
            scene = m_post->beginScene(width, height);
            if (!scene) return;
            sceneW = m_post->sceneWidth();
            sceneH = m_post->sceneHeight();
        }
        const float aspect = float(sceneW) / float(sceneH > 0 ? sceneH : 1);
        // The camera looks left of the hero, so it stands on the right of the screen beside the menu
        const float shiftX = std::getenv("HD_POSE") ? 0.0f : m_screen == Screen::Inventory ? -1.55f : -1.25f;
        const float distZ = m_screen == Screen::Inventory ? 4.3f : 4.6f;
        const glm::vec3 eye = kPreviewSpot + glm::vec3(0.0f, 1.25f, distZ);
        const glm::vec3 at = kPreviewSpot + glm::vec3(shiftX, 0.95f, 0.0f);
        const glm::mat4 view = glm::lookAt(eye, at, glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::mat4 viewProj = glm::perspectiveRH_ZO(glm::radians(40.0f), aspect, 0.1f, 30.0f) * view;

        mge::Lighting light;
        light.sunDirection = glm::normalize(glm::vec3(-0.5f, -0.8f, -0.6f));
        light.sunColor = glm::vec3(0.75f, 0.68f, 0.6f);
        light.skyAmbient = glm::vec3(0.3f, 0.31f, 0.38f);
        light.groundAmbient = glm::vec3(0.12f, 0.1f, 0.09f);
        light.fog = false;
        m_renderer->setLighting(light);
        m_renderer->setShadows(nullptr);
        m_renderer->setLocalLights({mge::LocalLight::point(kPreviewSpot + glm::vec3(1.6f, 1.6f, 1.2f),
                                                           {1.0f, 0.6f, 0.3f}, 1.4f, 6.0f)});
        const bool skinned = mge::prepareSkinnedModels(m_registry, *m_palette);
        m_queue.clear();
        mge::enqueueModelEntities(m_registry, m_queue);
        m_queue.sort(eye, glm::normalize(at - eye));
        m_instances->clear();
        const std::vector<mge::InstanceBatch> batches = mge::batchQueue(m_queue, m_instances->instances());
        m_instances->upload();
        if (m_renderer->begin(cmd, scene, sceneW, sceneH, glm::vec4(0.025f, 0.022f, 0.03f, 1.0f))) {
            m_renderer->setCamera(viewProj, eye);
            m_renderer->submit(batches, *m_instances);
            if (skinned) mge::drawSkinnedModels(m_registry, *m_renderer, *m_palette);
            m_renderer->end();
        }
        if (m_post) {
            if (m_sightPass >= 0) m_post->setPassEnabled(m_sightPass, false);
            m_post->apply(cmd, target, m_clock);
        }
        drawUi(cmd, target, width, height, viewProj, false);
    }

    // Draws one frame of the game, in order:
    //   1. the camera (with its shake) and the lighting;
    //   2. every model entity into a sorted draw queue;
    //   3. the shadow map, from that queue;
    //   4. culling: what is off screen or behind walls is dropped;
    //   5. local lights (bonfire, nearest torches, lantern, bolts, fire, beacon);
    //   6. the scene: models, bolts, pickups, particles;
    //   7. post-processing (bloom, vignette) and then the 2D UI on top
    void HollowDescentApp::renderTo(mge::CommandBuffer& cmd, SDL_GPUTexture* target, std::uint32_t width,
                                    std::uint32_t height) {
        if (m_previewKey.playerClass >= 0) {
            renderPreview(cmd, target, width, height);
            return;
        }
        if (!m_game) {
            drawUi(cmd, target, width, height, glm::mat4(1.0f), true);
            return;
        }
        SDL_GPUTexture* scene = target;
        std::uint32_t sceneW = width, sceneH = height;
        if (m_post) {
            scene = m_post->beginScene(width, height);
            if (!scene) return;
            sceneW = m_post->sceneWidth();
            sceneH = m_post->sceneHeight();
        }
        const float aspect = float(sceneW) / float(sceneH > 0 ? sceneH : 1);
        mge::Transform camTransform;
        m_camera.apply(camTransform);
        if (m_shake > 0.0f && m_settings.cameraShake > 0.0f) {
            const float s = m_shake * m_shake * 0.08f * m_settings.cameraShake;
            camTransform.position +=
                glm::vec3(std::sin(m_clock * 71.0f), std::sin(m_clock * 53.0f), 0.0f) * s;
        }
        const float fovY = glm::radians(m_settings.fieldOfView);
        const glm::mat4 view = glm::inverse(camTransform.localMatrix());
        const glm::mat4 proj = glm::perspectiveRH_ZO(fovY, aspect, 0.1f, 90.0f);
        const glm::mat4 viewProj = proj * view;
        const glm::vec3 eye = camTransform.position;
        const glm::vec3 forward = -glm::vec3(glm::inverse(view)[2]);
        // Sounds are heard from the camera, in the room of this stratum
        m_listener = eye;
        m_listenerRight = glm::vec3(glm::inverse(view)[0]);
        setRoomReverb(hd::actOf(m_game->depth()));

        // Collect the models (static and skinned) to draw
        const mge::Lighting light = lighting();
        m_renderer->setLighting(light);
        const bool skinned = mge::prepareSkinnedModels(m_registry, *m_palette);
        m_queue.clear();
        mge::enqueueModelEntities(m_registry, m_queue);
        m_queue.sort(eye, forward);

        const hd::Dungeon& dungeon = m_game->dungeon();
        const glm::vec3 bonfire = dungeon.bonfire();
        if (m_shadows && m_settings.shadows) {
            const mge::ShadowCascades cascades = mge::computeShadowCascades(
                view, fovY, aspect, 0.1f, light.sunDirection, m_shadows->settings());
            m_perf.shadowDraws = 0;
            m_shadows->render(cmd, cascades, [&](mge::ShadowPass& pass) {
                pass.submit(m_queue);
                if (skinned) mge::drawSkinnedModels(m_registry, pass, *m_palette);
                m_perf.shadowDraws += pass.drawCalls();
            });
            m_renderer->setShadows(m_shadows.get());
        } else {
            m_renderer->setShadows(nullptr);
        }

        // Culling, after the shadows (something out of view can still cast into it): what the camera
        // can't see, or what stands behind the walls, is never drawn
        m_perf.queued = m_queue.size();
        m_perf.culled = cullHidden(viewProj, eye);
        m_instances->clear();
        // Batches are split by 12 m cells (about twice a torch's reach): each instanced draw takes the 8
        // local lights nearest its own pieces, not 8 of the whole floor, so walls don't flicker as the
        // culling changes which pieces a batch holds
        constexpr float kLightCell = 12.0f;
        const std::vector<mge::InstanceBatch> batches =
            mge::batchQueue(m_queue, m_instances->instances(), kLightCell);
        m_instances->upload();

        // Lights: bonfire, the nearest torches, a faint lantern, bolts, fire, and the trapdoor's beacon
        const glm::vec3 me = m_game->player().position();
        const float flicker = 0.85f + 0.1f * std::sin(m_clock * 13.0f) + 0.05f * std::sin(m_clock * 31.0f);
        std::vector<mge::LocalLight> lights;
        lights.push_back(mge::LocalLight::point(bonfire + glm::vec3(0.0f, 0.9f, 0.0f), {1.0f, 0.55f, 0.2f},
                                                (1.8f + m_restFlash * 2.5f) * flicker, 10.0f));
        // Every torch within 28 m of the hero, faded out over the last 6 m: a fixed "nearest 10" made far
        // torches switch on and off as the hero walked. Each flickers at its own pace (its index)
        constexpr float kTorchReach = 28.0f, kTorchFade = 6.0f;
        for (std::size_t i = 0; i < m_torches.size(); ++i) {
            const float distance = glm::length(m_torches[i].flame - me);
            const float fade = std::clamp((kTorchReach - distance) / kTorchFade, 0.0f, 1.0f);
            if (fade <= 0.0f) continue;
            const float f = 0.85f + 0.15f * std::sin(m_clock * (9.0f + float(i % 7)) + float(i) * 1.7f);
            lights.push_back(
                mge::LocalLight::point(m_torches[i].flame, {1.0f, 0.6f, 0.25f}, 0.9f * f * fade, 7.5f));
        }
        lights.push_back(mge::LocalLight::point(me + glm::vec3(0.0f, 2.6f, 0.0f), {0.9f, 0.8f, 0.65f},
                                                m_game->hasLantern() ? 1.3f : 0.7f,
                                                m_game->hasLantern() ? 14.0f : 9.0f));
        if (!m_game->bossAlive())
            lights.push_back(mge::LocalLight::point(dungeon.trapdoor() + glm::vec3(0.0f, 1.5f, 0.0f),
                                                    {0.4f, 0.8f, 1.0f}, 2.2f * flicker, 12.0f));
        if (m_game->dungeon().hasAltar()) // Its basin of soul-fire
            lights.push_back(mge::LocalLight::point(m_game->dungeon().altar() + glm::vec3(0.0f, 1.6f, -1.5f),
                                                    glm::vec3(0.45f, 0.75f, 1.0f), 1.6f, 6.0f));
        for (const hd::TabletSpawn& tab : m_game->dungeon().tablets())
            if (glm::length(tab.position - me) < 16.0f)
                lights.push_back(mge::LocalLight::point(tab.position + glm::vec3(0.0f, 1.1f, 0.0f),
                                                        {0.4f, 0.75f, 1.0f}, 0.8f, 4.5f));
        for (const hd::Bolt& b : m_game->bolts())
            if (b.kind != hd::BoltKind::Knife && b.kind != hd::BoltKind::VenomDart) {
                const glm::vec3 col = b.kind == hd::BoltKind::FrostFlask ? glm::vec3(0.4f, 0.85f, 1.0f)
                                      : b.kind == hd::BoltKind::AcidBomb ? glm::vec3(0.4f, 1.0f, 0.25f)
                                      : b.fromPlayer                     ? glm::vec3(1.0f, 0.6f, 0.2f)
                                                                         : glm::vec3(0.6f, 0.4f, 1.0f);
                const float intensity =
                    (b.kind == hd::BoltKind::Firebomb || b.kind == hd::BoltKind::FrostFlask ||
                     b.kind == hd::BoltKind::AcidBomb)
                        ? 0.9f
                        : 1.5f;
                lights.push_back(mge::LocalLight::point(b.position, col, intensity, 4.0f));
            }
        if (m_showcase) {
            const glm::vec3 c = dungeon.trapdoor();
            lights.push_back(
                mge::LocalLight::point(c + glm::vec3(-4.0f, 3.0f, -1.0f), {1.0f, 0.95f, 0.85f}, 1.0f, 12.0f));
            lights.push_back(
                mge::LocalLight::point(c + glm::vec3(4.0f, 3.0f, -1.0f), {1.0f, 0.95f, 0.85f}, 1.0f, 12.0f));
        }
        m_renderer->setLocalLights(lights);
        m_restFlash = std::max(0.0f, m_restFlash - 0.02f);

        if (m_renderer->begin(cmd, scene, sceneW, sceneH, glm::vec4(light.fogColor, 1.0f))) {
            m_renderer->setCamera(viewProj, eye);
            m_renderer->submit(batches, *m_instances);
            for (const hd::Bolt& b : m_game->bolts()) {
                if (b.kind == hd::BoltKind::Magic || b.kind == hd::BoltKind::AcidBomb) {
                    m_renderer->draw(b.fromPlayer ? m_playerBoltMesh : m_boltMesh,
                                     glm::translate(glm::mat4(1.0f), b.position));
                    continue;
                }
                // Thrown: knives/darts point along their flight and spin; flasks/bombs tumble
                const glm::vec3 dir = glm::normalize(b.velocity);
                glm::mat4 m = glm::translate(glm::mat4(1.0f), b.position);
                const glm::vec3 up(0.0f, 1.0f, 0.0f);
                const glm::vec3 axis = glm::cross(up, dir);
                if (glm::length(axis) > 1e-4f)
                    m = glm::rotate(m, std::acos(glm::clamp(glm::dot(up, dir), -1.0f, 1.0f)),
                                    glm::normalize(axis));
                const bool straight = b.kind == hd::BoltKind::Knife || b.kind == hd::BoltKind::VenomDart;
                m = glm::rotate(m, m_clock * (straight ? 30.0f : 9.0f), up);
                const hd::Consumable c = b.kind == hd::BoltKind::Knife        ? hd::Consumable::ThrowingKnife
                                         : b.kind == hd::BoltKind::VenomDart  ? hd::Consumable::VenomDart
                                         : b.kind == hd::BoltKind::FrostFlask ? hd::Consumable::FrostFlask
                                                                              : hd::Consumable::Firebomb;
                drawModel(m_kit.consumable(c), glm::scale(m, glm::vec3(1.4f)));
            }
            drawAltarWares();
            for (const hd::Pickup& pk : m_game->pickups()) {
                const float bob = 0.15f * std::sin(m_clock * 3.0f + pk.position.x);
                const glm::mat4 at =
                    glm::translate(glm::mat4(1.0f), pk.position + glm::vec3(0, 0.1f + bob, 0));
                if (pk.kind == hd::PickupKind::Souls)
                    drawModel(m_kit.souls(),
                              glm::scale(glm::rotate(at, m_clock, glm::vec3(0, 1, 0)), glm::vec3(0.6f)));
                else
                    m_renderer->draw(m_healMesh, glm::translate(at, glm::vec3(0, 0.2f, 0)));
            }
            for (const hd::ArmorPickup& a : m_game->armorPickups()) {
                if (a.taken) continue;
                const float bob = 0.1f * std::sin(m_clock * 2.0f + a.position.x);
                drawPickup(
                    m_kit.model(pieceModel(a.armor)),
                    glm::rotate(glm::translate(glm::mat4(1.0f), a.position + glm::vec3(0, 0.55f + bob, 0)),
                                m_clock * 1.2f, glm::vec3(0, 1, 0)));
            }
            if (m_screen == Screen::Relic && m_game->choosingRelic()) drawRelicChoice(view, me);
            if (skinned) mge::drawSkinnedModels(m_registry, *m_renderer, *m_palette);
            const glm::mat4 inv = glm::inverse(view);
            const glm::vec3 right(inv[0]), up(inv[1]);
            m_particles->add(m_fire, eye, right, up);
            for (const Torch& t : m_torches)
                if (glm::length(t.flame - me) < 26.0f) m_particles->add(t.fire, eye, right, up);
            for (const EnemyView& v : m_enemyViews)
                if (v.aura) m_particles->add(v.auraEmitter, eye, right, up);
            m_particles->add(m_beacon, eye, right, up);
            m_particles->add(m_embers, eye, right, up);
            m_particles->add(m_boltTrail, eye, right, up);
            m_particles->add(m_dust, eye, right, up);
            m_particles->add(m_ring, eye, right, up);
            m_particles->add(m_sparks, eye, right, up);
            m_particles->add(m_glint, eye, right, up);
            m_particles->flush(*m_renderer);
            m_renderer->end();
            m_perf.draws = m_renderer->stats().totalDrawCalls();
            m_perf.triangles = m_renderer->stats().totalTriangles();
        }
        if (m_post) {
            updateSight(viewProj, float(width) / float(height > 0 ? height : 1));
            m_post->apply(cmd, target, m_clock);
        }
        drawUi(cmd, target, width, height, viewProj, false);
    }

    // The soul altar's relics, floating over it
    void HollowDescentApp::drawAltarWares() {
        const hd::Dungeon& d = m_game->dungeon();
        if (!d.hasAltar()) return;
        const glm::vec3 table = d.altar() + glm::vec3(0.0f, 1.32f, -1.2f);
        static const glm::vec3 spots[] = {{-0.45f, 0.0f, 0.08f}, {0.0f, 0.0f, 0.18f}, {0.45f, 0.0f, 0.08f}};
        const std::vector<hd::ShopItem>& stock = m_game->stock(hd::Shop::Altar);
        for (std::size_t i = 0; i < stock.size() && i < 3; ++i) {
            if (stock[i].sold) continue;
            const float bob = 0.05f * std::sin(m_clock * 2.0f + float(i) * 2.1f);
            glm::mat4 m = glm::translate(glm::mat4(1.0f), table + spots[i] + glm::vec3(0.0f, bob, 0.0f));
            m = glm::rotate(m, m_clock * 0.8f + float(i), glm::vec3(0.0f, 1.0f, 0.0f));
            const hd::Offer& o = stock[i].offer;
            if (o.kind == hd::OfferKind::Consumable)
                drawModel(m_kit.consumable(o.item), m);
            else if (o.kind == hd::OfferKind::Relic && m_kit.hasModel(relicModel(o.relic)))
                drawModel(m_kit.model(relicModel(o.relic)), glm::scale(m, glm::vec3(0.8f)));
        }
    }

    // The dungeon sight pass's parameters for this frame (see render/shaders/dungeon_sight.frag): how much
    // the dark is lifted (the Visibility setting; deeper strata are darker, so they get a little more), where
    // the hero stands on screen, and the stratum's tint for the floor under the blacks
    void HollowDescentApp::updateSight(const glm::mat4& viewProj, float aspect) {
        if (m_sightPass < 0) return;
        const float v = m_settings.visibility;
        m_post->setPassEnabled(m_sightPass, v > 0.0f);
        const int act = std::clamp(hd::actOf(m_game->depth()), 0, hd::kActs - 1);
        static const glm::vec3 tint[hd::kActs] = {
            {0.05f, 0.055f, 0.08f}, {0.035f, 0.065f, 0.06f}, {0.075f, 0.04f, 0.04f}, {0.07f, 0.055f, 0.03f}};
        const glm::vec4 clip = viewProj * glm::vec4(heroPose().position + glm::vec3(0.0f, 1.0f, 0.0f), 1.0f);
        glm::vec2 hero(0.5f, 0.6f);
        if (clip.w > 0.01f) hero = {clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f};
        const float deeper = 1.0f + 0.15f * float(act);
        m_post->setPassParams(m_sightPass,
                              {glm::vec4(0.55f * v * deeper, 0.9f * v, 0.8f, 0.6f * v),
                               glm::vec4(hero, 0.45f, aspect), glm::vec4(tint[act], 0.0f), glm::vec4(0.0f)});
    }

    // Draws a model that is not an entity (bolts, pickups, relics)
    void HollowDescentApp::drawModel(const mge::GpuModel& model, const glm::mat4& transform) {
        for (const mge::GpuModelNode& node : model.nodes) drawNode(model, node, transform);
    }

    // Removes from the queue what the camera can't see or what the occluders (walls) hide; returns how many
    auto HollowDescentApp::cullHidden(const glm::mat4& viewProj, const glm::vec3& eye) -> std::size_t {
        const Timed timed(m_perf.cullAcc);
        const mge::Frustum frustum = mge::Frustum::fromViewProjection(viewProj);
        m_occlusion.begin(viewProj);
        for (const mge::Aabb& box : m_occluders) {
            const glm::vec3 nearest = glm::clamp(eye, box.min, box.max);
            if (glm::length(nearest - eye) > kOccluderRange) continue; // Far walls hide little, cost the same
            if (glm::all(glm::greaterThan(eye, box.min - 0.3f)) &&
                glm::all(glm::lessThan(eye, box.max + 0.3f)))
                continue; // The camera inside (or touching) a wall must not hide the whole room
            if (frustum.intersects(box)) m_occlusion.addOccluder(box);
        }
        m_occlusion.finish();
        return m_queue.cull(&frustum, &m_occlusion);
    }

    void HollowDescentApp::drawNode(const mge::GpuModel& model, const mge::GpuModelNode& node,
                                    const glm::mat4& transform) {
        if (node.meshIndex < 0) return;
        for (const mge::GpuModelPrimitive& prim : model.meshes[std::size_t(node.meshIndex)].primitives) {
            const mge::Texture2D* tex =
                prim.textureIndex >= 0 ? model.textures[std::size_t(prim.textureIndex)].get() : nullptr;
            m_renderer->draw(prim.mesh, transform * node.modelMatrix, tex, prim.pass);
        }
    }

    // The three relics on offer, floating over the hero during a choice
    void HollowDescentApp::drawRelicChoice(const glm::mat4& view, glm::vec3 hero) {
        const glm::vec3 right = glm::normalize(glm::vec3(glm::inverse(view)[0]));
        const std::array<hd::Offer, 3> choice = m_game->relicChoice();
        for (int i = 0; i < 3; ++i) {
            const hd::Offer offer = choice[std::size_t(i)];
            const float bob = 0.06f * std::sin(m_clock * 2.0f + float(i) * 2.1f);
            const float size = i == m_relicHover ? 3.4f : 2.5f;
            const glm::vec3 at = hero + right * (float(i - 1) * 1.25f) + glm::vec3(0, 2.1f + bob, 0);
            const glm::mat4 m = glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), at),
                                                       m_clock * 0.9f + float(i), glm::vec3(0, 1, 0)),
                                           glm::vec3(size));
            if (offer.kind == hd::OfferKind::Souls)
                drawModel(m_kit.souls(), glm::scale(m, glm::vec3(0.35f)));
            else if (offer.kind == hd::OfferKind::Consumable)
                drawModel(m_kit.consumable(offer.item), m);
            else if (offer.kind == hd::OfferKind::WeaponUpgrade) { // The weapon itself, around its middle
                const mge::GpuModel& w = weaponModel(m_game->player().weapon());
                drawModel(w, glm::translate(glm::scale(m, glm::vec3(0.42f)), -modelCentre(w)));
            } else if (m_kit.hasModel(relicModel(offer.relic)))
                drawModel(m_kit.model(relicModel(offer.relic)), m);
        }
    }

    // A floor pickup, bobbing and turning
    void HollowDescentApp::drawPickup(const mge::GpuModel& model, const glm::mat4& at) {
        auto side = [&](const mge::GpuModelNode& node) {
            const std::string& n = node.name;
            const bool pair = n.size() > 2 && n[n.size() - 2] == '_';
            return !pair ? 0.0f : n.back() == 'l' ? 1.0f : n.back() == 'r' ? -1.0f : 0.0f;
        };
        bool pairs = true;
        for (const mge::GpuModelNode& node : model.nodes)
            if (node.meshIndex >= 0 && side(node) == 0.0f) pairs = false;
        if (!pairs) {
            drawModel(model, glm::translate(at, -modelCentre(model)));
            return;
        }
        for (std::size_t n = 0; n < model.nodes.size(); ++n) {
            const mge::GpuModelNode& node = model.nodes[n];
            if (node.meshIndex < 0) continue;
            drawNode(
                model, node,
                glm::translate(at, glm::vec3(side(node) * 0.14f, 0.0f, 0.0f) - modelCentre(model, int(n))));
        }
    }

} // namespace hd::app
