// Building what the game draws: the floor's pieces, props and chests, the hero and its gear, creatures,
// occluders
#include "app/core/App.h"

namespace hd::app {

    // Builds the hero's model: the race's body, modular armor/robe pieces across all slots, hair (all
    // races when the helm allows), then the weapons and shield in hand.
    void HollowDescentApp::spawnHero(hd::Actor& actor, hd::PlayerClass playerClass, const Appearance& look,
                                     const WornArmor& armor) {
        std::vector<std::string> parts;
        std::vector<std::string_view> hidden;
        for (int s = 0; s < hd::kArmorSlotCount; ++s) {
            const auto slot = hd::ArmorSlot(s);
            const hd::ArmorId id = armor[std::size_t(s)];
            if (slot == hd::ArmorSlot::Shield || id == hd::ArmorId::Count) continue;
            parts.push_back(armorModel(id));
            for (const std::string_view seg : hiddenUnder(id)) hidden.push_back(seg);
        }
        std::string hair;
        if (!hidesHair(armor[std::size_t(hd::ArmorSlot::Helm)]))
            hair = look.female                                 ? "hair_long"
                   : look.race == Race::Orc                    ? "hair_topknot"
                   : playerClass == hd::PlayerClass::Barbarian ? "hair_braid"
                                                               : "hair_short";
        spawnHumanoid(actor, bodyModel(look.race, look.female), parts, hair, hidden);
    }

    // Model file names for gear (assets/game/...): armour pieces, shields, weapons
    auto HollowDescentApp::armorModel(hd::ArmorId a) -> std::string {
        std::string name = "armor_" + std::string(hd::armorDef(a).name);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return c == ' ' ? '_' : char(std::tolower(c)); });
        return name;
    }

    auto HollowDescentApp::wornArmor() const -> WornArmor {
        WornArmor out{};
        for (int s = 0; s < hd::kArmorSlotCount; ++s)
            out[std::size_t(s)] = m_game->player().armor(hd::ArmorSlot(s));
        return out;
    }

    // Rebuilds the hero's model (after a gear change)
    void HollowDescentApp::respawnPlayer() {
        for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
        m_playerGear.clear();
        hd::Actor::detach(m_registry, m_heldFlask);
        m_player.destroy(m_registry);
        m_gearArmor = wornArmor();
        spawnHero(m_player, m_game->player().playerClass(), m_look, m_gearArmor);
        const hd::Actor& p = m_player;
        // Our own locomotion clips (assets-src/custom/anim_hd_clips.py), or the jog if the file lacks them
        auto ours = [&](const char* name) {
            return p.clip(name) >= 0 ? p.clip(name) : p.clip("Jog_Fwd_Loop");
        };
        // Our drink and backstab, or the library's nearest if the file lacks them
        auto oursOr = [&](const char* name, const char* fallback) {
            return p.clip(name) >= 0 ? p.clip(name) : p.clip(fallback);
        };
        m_heroClips = {p.clip("Jog_Fwd_Loop"),
                       ours("HD_Backpedal"),
                       ours("HD_Strafe_L"),
                       ours("HD_Strafe_R"),
                       p.clip("Roll"),
                       p.clip("Hit_Chest"),
                       p.clip("Idle_Shield_Break"),
                       oursOr("HD_Drink", "Consume"),
                       p.clip("Death01"),
                       p.clip("OverhandThrow"),
                       oursOr("HD_Backstab", "Sword_Attack")};
        m_gearWeapon = hd::WeaponId::Count;
    }

    // How each weapon is carried on the move, clear of the head (clips of anim_hd_clips.py)
    auto HollowDescentApp::carryClip(hd::WeaponId weapon) -> const char* {
        using W = hd::WeaponId;
        switch (weapon) {
        case W::Greataxe:
        case W::Greatsword:
        case W::Warhammer:
        case W::Claymore:
        case W::Battleaxe: return "HD_Carry_Shoulder";
        case W::Halberd:
        case W::Spear:
        case W::Glaive: return "HD_Carry_Pole";
        case W::Staff:
        case W::AureliaScepter: return "HD_Carry_Staff";
        default: return hd::weaponDef(weapon).grip == hd::Grip::Dual ? "HD_Carry_Dual" : "HD_Carry_Low";
        }
    }

    // The weapon in the right hand, the shield on the left forearm
    void HollowDescentApp::attachGear(hd::Actor& actor, hd::WeaponId weapon, hd::ArmorId shield,
                                      std::vector<hd::Attachment>& out) {
        out.push_back(actor.attach(m_registry, weaponModel(weapon), "hand_r", rightGrip()));
        if (hd::weaponDef(weapon).grip == hd::Grip::Dual)
            out.push_back(actor.attach(m_registry, weaponModel(weapon), "hand_l", leftGrip()));
        else if (shield != hd::ArmorId::Count)
            out.push_back(actor.attach(m_registry, m_kit.model(shieldModel(shield)), "hand_l", shieldGrip()));
    }

    auto HollowDescentApp::pieceModel(hd::ArmorId a) -> std::string {
        return hd::armorDef(a).slot == hd::ArmorSlot::Shield ? shieldModel(a) : armorModel(a);
    }

    auto HollowDescentApp::shieldModel(hd::ArmorId a) -> const char* {
        switch (a) {
        case hd::ArmorId::WoodenShield: return "wpn_shield_wooden";
        case hd::ArmorId::BucklerShield: return "wpn_shield_buckler";
        case hd::ArmorId::IronRoundShield: return "wpn_shield_iron_round";
        case hd::ArmorId::AureliaShield: return "wpn_shield_aurelia";
        case hd::ArmorId::TowerShield: return "wpn_shield_tower";
        default: return "wpn_shield"; // The kite shield
        }
    }

    // An animated character: a body on the universal rig plus outfit layers, sharing one skeleton
    void HollowDescentApp::spawnHumanoid(hd::Actor& actor, const std::string& body,
                                         const std::vector<std::string>& parts, const std::string& hair,
                                         const std::vector<std::string_view>& hidden) {
        const mge::GpuModel& model = m_kit.model(body);
        const std::vector<mge::AnimationClip>* clips =
            model.skins.empty() ? nullptr : &m_anims.clipsFor(model.skins[0].skeleton);
        actor.spawn(m_registry, model, clips, hidden);
        for (const std::string& part : parts)
            if (m_kit.hasModel(part)) actor.addLayer(m_registry, m_kit.model(part));
        if (!hair.empty() && m_kit.hasModel(hair)) actor.addLayer(m_registry, m_kit.model(hair));
    }

    auto HollowDescentApp::ownWeapon(hd::WeaponId w) -> std::string {
        std::string name = "wpn_" + std::string(hd::weaponDef(w).name);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return c == ' ' ? '_' : char(std::tolower(c)); });
        return name;
    }

    auto HollowDescentApp::weaponModel(hd::WeaponId w) const -> const mge::GpuModel& {
        return m_kit.model(ownWeapon(w));
    }

    // HD_SHOWCASE: all 16 native abyss creatures lined up in 2 rows of 8 in the boss room
    void HollowDescentApp::setupShowcase() {
        m_showcaseReady = true;
        const glm::vec3 centre = m_game->dungeon().trapdoor();
        m_game->setPlayer(centre + glm::vec3(0.0f, 0.0f, -3.6f), 0.0f);
        m_game->clearEnemies();
        for (int i = 0; i < hd::kEnemyKindCount; ++i) {
            const float x = (float(i % 8) - 3.5f) * 1.75f;
            const float z = i < 8 ? 0.8f : 4.2f;
            m_game->addEnemy(EnemyKind(i), centre + glm::vec3(x, 0.0f, z), kPi);
        }
        for (EnemyView& v : m_enemyViews) v.actor.destroy(m_registry);
        m_enemyViews.clear();
        for (std::size_t i = 0; i < m_game->enemies().size(); ++i) addEnemyView();
        m_camera.snap(m_game->player().position());
        m_camera.setLockOnTarget(centre + glm::vec3(0.0f, 1.2f, 2.5f));
    }

    // Swaps the models of what the hero holds and wears to match the rules' state
    void HollowDescentApp::refreshPlayerGear() {
        if (wornArmor() != m_gearArmor) respawnPlayer();
        if (m_gearWeapon == m_game->player().weapon() && m_gearShield == m_game->player().canBlock()) return;
        m_gearWeapon = m_game->player().weapon();
        m_gearShield = m_game->player().canBlock();
        for (hd::Attachment& a : m_playerGear) hd::Actor::detach(m_registry, a);
        m_playerGear.clear();
        attachGear(m_player, m_gearWeapon,
                   m_game->player().canBlock() ? m_game->player().armor(hd::ArmorSlot::Shield)
                                               : hd::ArmorId::Count,
                   m_playerGear);
        const hd::WeaponDef& w = hd::weaponDef(m_gearWeapon);
        // Clips for this grip (Universal Animation Library)
        const hd::Actor& p = m_player;
        const int idle = p.clip("Idle_Loop");
        auto clipOr = [&](const char* name) {
            const int c = p.clip(name);
            return c >= 0 ? c : idle;
        };
        GripClips g;
        g.idle = clipOr("Sword_Idle");
        g.block = m_game->player().canBlock() ? clipOr("Idle_Shield_Loop") : clipOr("Sword_Block");
        g.combo[0] = clipOr("Sword_Regular_A");
        g.combo[1] = clipOr("Sword_Regular_B");
        g.combo[2] = clipOr("Sword_Regular_C");
        // One heavy overhead blow (the blow at 0.42 s), not the four-swing Sword_Heavy_Combo squeezed
        // into it
        g.heavy = {clipOr("Sword_Attack"), 0.0f, 0.42f, 1.0f};
        g.riposte = clipOr("Sword_Dash");
        // The shield deflects, or the weapon alone (daggers, claws, rapier)
        const bool shield = m_game->player().canBlock();
        g.parry = clipOr(shield ? "HD_Parry" : "HD_Parry_Blade");
        g.parryHit = clipOr(shield ? "HD_Parry_Hit" : "HD_Parry_Blade_Hit");
        const char* carry = carryClip(m_gearWeapon);
        g.carry = p.clip(carry);
        g.carryBoth = w.grip == hd::Grip::Dual;
        if (w.grip == hd::Grip::Dual) {
            g.combo[0] = clipOr("Melee_Hook");
            g.combo[1] = clipOr("Sword_Regular_B");
            g.combo[2] = clipOr("Sword_Regular_C");
            g.heavy = {clipOr("Sword_Regular_Combo"), 1.1f, 1.54f, 2.1f}; // Its last, lunging stab
        } else if (w.grip == hd::Grip::Magic) {
            g.idle = clipOr("Spell_Simple_Idle_Loop");
            g.combo[0] = g.combo[1] = g.combo[2] = clipOr("Spell_Simple_Shoot");
            g.heavy = {
                clipOr(w.magicHeavy == hd::MagicHeavy::Nova ? "Spell_Simple_Enter" : "Spell_Simple_Shoot")};
        }
        m_gripClips = g;
    }

    // Removes every entity of the last floor
    void HollowDescentApp::clearFloor() {
        for (const mge::Entity e : m_floorEntities)
            if (m_registry.valid(e)) m_registry.destroy(e);
        m_floorEntities.clear();
        for (EnemyView& v : m_enemyViews) v.actor.destroy(m_registry);
        m_enemyViews.clear();
        m_enemyGhosts.clear();
        m_bossGhost = {};
        for (hd::Actor& a : m_chestActors) a.destroy(m_registry);
        m_chestActors.clear();
        m_chestCoins.clear();
        m_merchant.destroy(m_registry);
        m_lyra.destroy(m_registry);
        m_krag.destroy(m_registry);
        m_torches.clear();
        m_cutaways.clear();
        m_cutawayOf.clear();
        m_props.clear();
        m_spikes.clear();
        m_gates.clear();
        m_weaponViews.clear();
        m_itemViews.clear();
    }

    // Places a static model in the world as entities (one per mesh node)
    auto HollowDescentApp::place(const mge::GpuModel& model, const glm::vec3& position, float yaw,
                                 float scale) -> std::vector<mge::Entity> {
        const mge::Entity holder = m_registry.create();
        mge::Transform t;
        t.position = position;
        t.rotation = glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        t.scale = glm::vec3(scale);
        m_registry.add<mge::Transform>(holder, t);
        const mge::ModelInstance instance = mge::instantiateModel(m_registry, model);
        for (const mge::Entity e : instance.rootEntities) m_registry.add<mge::Parent>(e, mge::Parent{holder});
        std::vector<mge::Entity> all{holder};
        all.insert(all.end(), instance.entities.begin(), instance.entities.end());
        m_floorEntities.insert(m_floorEntities.end(), all.begin(), all.end());
        return all;
    }

    auto HollowDescentApp::nodeEntity(const mge::GpuModel& model, const std::vector<mge::Entity>& placed,
                                      std::string_view name) -> mge::Entity {
        for (std::size_t i = 0; i < model.nodes.size(); ++i)
            if (model.nodes[i].name == name) return placed[i + 1];
        return {};
    }

    // Builds the floor's models from the Dungeon's pieces: floors, walls, gates, props, torches (with their
    // fire), chests, the bonfire, the creatures' models; then the occluders used for culling
    void HollowDescentApp::buildFloor() {
        clearFloor();
        buildOccluders();
        const hd::Dungeon& d = m_game->dungeon();
        const int act = hd::actOf(d.depth());
        int banner = 0;
        for (const hd::Piece& piece : d.pieces()) {
            std::vector<mge::Entity> placed;
            if (piece.kind == hd::PieceKind::Candles)
                place(m_kit.model("prop_candles"), piece.position, piece.yaw, 1.6f);
            else if (const mge::GpuModel* model = m_kit.piece(piece.kind, act))
                placed = place(*model, piece.position, piece.yaw);
            const glm::vec3 inward(std::sin(piece.yaw), 0.0f, std::cos(piece.yaw));
            if (piece.kind == hd::PieceKind::WallTorch) {
                const glm::vec3 base = piece.position + inward * 0.5f + glm::vec3(0.0f, 2.1f, 0.0f);
                const std::vector<mge::Entity> torch = place(m_kit.torch(), base, piece.yaw);
                placed.insert(placed.end(), torch.begin(), torch.end());
                mge::ParticleEmitterDesc flame = mge::particles::fire();
                flame.rate = 28.0f;
                flame.radius = 0.08f;
                flame.sizeMin = 0.16f;
                flame.sizeMax = 0.26f;
                flame.capacity = 64;
                flame.seed = std::uint64_t(m_torches.size() + 1);
                m_torches.push_back({base + inward * 0.42f + glm::vec3(0.0f, 0.75f, 0.0f),
                                     mge::ParticleEmitter(flame), int(m_cutaways.size())});
            } else if (piece.kind == hd::PieceKind::WallBanner) {
                const std::vector<mge::Entity> cloth =
                    place(m_kit.banner(banner++), piece.position, piece.yaw);
                placed.insert(placed.end(), cloth.begin(), cloth.end());
            }
            switch (piece.kind) {
            case hd::PieceKind::Wall:
            case hd::PieceKind::WallCracked:
            case hd::PieceKind::WallTorch:
            case hd::PieceKind::WallBanner:
            case hd::PieceKind::Pillar:
            case hd::PieceKind::Column: addCutaway(piece, placed); break;
            default: break;
            }
        }
        place(m_kit.bonfire(), d.bonfire(), 0.6f, 0.85f);
        // The trapdoor: a shut grate until the boss falls
        m_grateClosed = place(m_kit.grate(false, act), d.trapdoor() + glm::vec3(0.0f, 0.01f, 0.0f), 0.0f)[0];
        m_grateOpen = place(m_kit.grate(true, act), d.trapdoor() + glm::vec3(0.0f, -6.0f, 0.0f), 0.0f)[0];
        for (const hd::Gate& g : d.gates())
            m_gates.push_back(place(m_kit.gate(act), g.position + glm::vec3(0, -4.2f, 0), g.yaw)[0]);
        for (const hd::SpikeTrap& t : d.traps()) {
            const std::vector<mge::Entity> placed = place(m_kit.spikes(act), t.center, 0.0f);
            m_spikes.push_back(nodeEntity(m_kit.spikes(act), placed, "spikes"));
        }
        // Barrels and crates (scaled to the props' collision boxes)
        for (const hd::BreakableSpawn& b : d.breakables()) {
            const bool barrel = b.kind == hd::BreakableKind::Barrel;
            m_props.push_back(place(m_kit.model(barrel ? "prop_barrel" : "prop_crate"), b.position, b.yaw,
                                    barrel ? 1.8f : 1.4f));
        }
        // Chests open with their own animation (the golden one is bigger and full of coins)
        m_chestActors.clear();
        m_chestActors.resize(m_game->chests().size());
        m_chestOpenTime.assign(m_game->chests().size(), 0.0f);
        for (std::size_t i = 0; i < m_game->chests().size(); ++i) {
            const hd::Chest& c = m_game->chests()[i];
            m_chestCoins.push_back({});
            if (c.kind == hd::ChestKind::Shrine) continue;
            const bool golden = c.kind == hd::ChestKind::Golden && m_kit.hasModel("prop_chest_gold");
            m_chestActors[i].spawn(m_registry, m_kit.model(golden ? "prop_chest_gold" : "prop_chest"));
            if (c.kind == hd::ChestKind::Golden)
                m_chestCoins.back() = place(m_kit.model("prop_coin_pile"),
                                            c.position + glm::vec3(1.1f, 0.0f, 0.4f), c.yaw, 1.4f)[0];
        }
        // The Peddler: a hooded old quartermaster in worn modular travelling gear
        if (m_game->dungeon().hasMerchant()) {
            const WornArmor peddlerArmor{hd::ArmorId::ScoutHood, hd::ArmorId::LeatherJerkin,
                                         hd::ArmorId::LeatherGloves, hd::ArmorId::LeatherBoots,
                                         hd::ArmorId::Count};
            spawnHero(m_merchant, hd::PlayerClass::Rogue, {Race::Human, false}, peddlerArmor);
            m_merchantYaw = 0.0f;
        }
        // Archivist Lyra: elf keeper in Aurelia Arcanist vestments
        if (m_game->dungeon().hasLyra()) {
            const WornArmor lyraArmor{hd::ArmorId::ArcanistCirclet, hd::ArmorId::ArcanistRobe,
                                      hd::ArmorId::ArcanistCuffs, hd::ArmorId::ArcanistVestments,
                                      hd::ArmorId::Count};
            spawnHero(m_lyra, hd::PlayerClass::Mage, {Race::Elf, true}, lyraArmor);
            m_lyraYaw = 0.0f;
        }
        // Forgemaster Krag: orc smith in Exile fur harness & plate gauntlets
        if (m_game->dungeon().hasKrag()) {
            const WornArmor kragArmor{hd::ArmorId::ExileCrown, hd::ArmorId::ExileHarness,
                                      hd::ArmorId::PlateGauntlets, hd::ArmorId::ExileGreaves,
                                      hd::ArmorId::Count};
            spawnHero(m_krag, hd::PlayerClass::Barbarian, {Race::Orc, false}, kragArmor);
            m_kragYaw = 0.0f;
        }
        // Carved lore tablets
        for (const hd::TabletSpawn& tab : d.tablets())
            if (m_kit.hasModel("prop_lore_tablet"))
                place(m_kit.model("prop_lore_tablet"), tab.position, tab.yaw, 1.0f);
        for (std::size_t i = 0; i < m_game->enemies().size(); ++i) addEnemyView();
        for (const hd::FloorItem& it : m_game->items())
            m_itemViews.push_back(place(m_kit.item(it.kind), it.position, 0.0f)[0]);
        m_lockedEnemy = -1;
        m_camera.clearLockOn();
        m_camera.snap(m_game->player().position());
        m_fade = 1.0f;
        showBanner("Depth " + std::to_string(d.depth()), actName(d.depth()),
                   std::string(hd::lore::epitaph(d.depth())));
        m_progress.onDepthReached(d.depth());
        saveProgress();
        refreshPlayerGear();
        MGE_LOG_INFO("HollowDescent", "Depth ", d.depth(), " (seed ", m_game->runSeed(), ")\n", d.toString());
    }

    // The model and animation state for the newest creature (its look from lookFor(), App.h)
    void HollowDescentApp::addEnemyView() {
        const hd::Enemy& e = m_game->enemies()[m_enemyViews.size()];
        EnemyView v;
        const std::size_t index = m_enemyViews.size();
        const EnemyLook look =
            lookFor(e.kind, m_showcase ? index : std::size_t(mge::hash2i(int(index), m_game->depth(), 77u)));
        spawnHumanoid(v.actor, look.body, look.parts);
        v.zombie = look.zombie;
        if (!look.right.empty()) v.actor.attach(m_registry, m_kit.model(look.right), "hand_r", rightGrip());
        if (!look.left.empty())
            v.actor.attach(m_registry, m_kit.model(look.left), "hand_l",
                           look.shield ? shieldGrip() : leftGrip());
        v.idleOffset = float(m_enemyViews.size()) * 0.37f;
        if (e.elite != hd::Elite::None) {
            static const glm::vec4 colors[] = {{1, 1, 1, 1},
                                               {1.0f, 0.4f, 0.1f, 0.9f},
                                               {0.7f, 0.75f, 0.8f, 0.8f},
                                               {0.3f, 0.8f, 1.0f, 0.9f},
                                               {1.0f, 0.15f, 0.15f, 0.9f}};
            mge::ParticleEmitterDesc aura = mge::particles::fire();
            aura.rate = 22.0f;
            aura.radius = 0.6f;
            aura.sizeMin = 0.15f;
            aura.sizeMax = 0.3f;
            aura.capacity = 96;
            aura.seed = std::uint64_t(m_enemyViews.size() + 100);
            const glm::vec4 c = colors[std::size_t(e.elite)];
            aura.colorOverLife = mge::ParticleGradient::fade(c, glm::vec4(glm::vec3(c) * 0.5f, 0.0f));
            v.auraEmitter = mge::ParticleEmitter(aura);
            v.aura = true;
        }
        m_enemyViews.push_back(std::move(v));
    }

    // Boxes for the walls, used to cull what stands behind them
    void HollowDescentApp::buildOccluders() {
        m_occluders.clear();
        struct Wall {
            float line, from, to; // Along X (line = z) or along Z (line = x)
        };
        std::vector<Wall> alongX, alongZ;
        constexpr float kInset = 0.15f;
        for (const hd::Obstacle& o : m_game->dungeon().obstacles()) {
            if (o.gate || o.breakable >= 0 || o.size.y < hd::kWallHeight * 0.9f) continue;
            const glm::vec3 half = o.size * 0.5f;
            if (half.x > half.z * 2.0f)
                alongX.push_back({o.center.z, o.center.x - half.x, o.center.x + half.x});
            else if (half.z > half.x * 2.0f)
                alongZ.push_back({o.center.x, o.center.z - half.z, o.center.z + half.z});
            else // A pillar
                m_occluders.push_back({o.center - half + kInset, o.center + half - kInset});
        }
        const auto merge = [&](std::vector<Wall>& walls, bool xAxis) {
            std::sort(walls.begin(), walls.end(), [](const Wall& a, const Wall& b) {
                return a.line != b.line ? a.line < b.line : a.from < b.from;
            });
            const float thick = hd::kWallThickness * 0.5f - kInset;
            for (std::size_t i = 0; i < walls.size();) {
                Wall w = walls[i++];
                while (i < walls.size() && walls[i].line == w.line && walls[i].from <= w.to + 0.01f)
                    w.to = std::max(w.to, walls[i++].to);
                const glm::vec3 lo = xAxis ? glm::vec3(w.from + kInset, kInset, w.line - thick)
                                           : glm::vec3(w.line - thick, kInset, w.from + kInset);
                const glm::vec3 hi = xAxis
                                         ? glm::vec3(w.to - kInset, hd::kWallHeight - kInset, w.line + thick)
                                         : glm::vec3(w.line + thick, hd::kWallHeight - kInset, w.to - kInset);
                m_occluders.push_back({lo, hi});
            }
        };
        merge(alongX, true);
        merge(alongZ, false);
    }

    auto HollowDescentApp::modelCentre(const mge::GpuModel& model, int only) -> glm::vec3 {
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (std::size_t n = 0; n < model.nodes.size(); ++n) {
            const mge::GpuModelNode& node = model.nodes[n];
            if (node.meshIndex < 0 || (only >= 0 && int(n) != only)) continue;
            for (const mge::GpuModelPrimitive& prim : model.meshes[std::size_t(node.meshIndex)].primitives)
                for (int c = 0; c < 8; ++c) {
                    const mge::Aabb& b = prim.localBounds;
                    const glm::vec3 corner(c & 1 ? b.max.x : b.min.x, c & 2 ? b.max.y : b.min.y,
                                           c & 4 ? b.max.z : b.min.z);
                    const glm::vec3 p = glm::vec3(node.modelMatrix * glm::vec4(corner, 1.0f));
                    lo = glm::min(lo, p);
                    hi = glm::max(hi, p);
                }
        }
        return lo.x <= hi.x ? (lo + hi) * 0.5f : glm::vec3(0.0f);
    }

    // The model file of each relic
    auto HollowDescentApp::relicModel(hd::Relic r) -> std::string {
        std::string name = "prop_relic_";
        for (const char c : hd::relicInfo(r).name)
            if (c == ' ')
                name += '_';
            else if (std::isalnum(static_cast<unsigned char>(c)))
                name += char(std::tolower(static_cast<unsigned char>(c)));
        return name;
    }

} // namespace hd::app
