#include "Stage.h"

#include <algorithm>

namespace {
constexpr float moveSpeed = 5.5f;
constexpr float jumpSpeed = 10.5f;
constexpr float gravity = 23.0f;
constexpr float maximumFallSpeed = 18.0f;

bool Overlaps(float center, const Platform& platform)
{
    return center + Player::HalfWidth > platform.left &&
        center - Player::HalfWidth < platform.right;
}
}

void Player::Update(float dt, PlayerInput input, const Platforms& platforms)
{
    if (input.practice) {
        sweepCooldown_ = burstCooldown_ = 0;
    } else {
        if (sweepCooldown_ > 0) --sweepCooldown_;
        if (burstCooldown_ > 0) --burstCooldown_;
    }
    if (!health_.Alive()) {
        MoveBody(dt, 0, false, platforms);
        return;
    }
    if (dodge_ > 0) --dodge_;
    if (hurt_ > 0) --hurt_;
    if (invulnerable_ > 0) --invulnerable_;

    const Move previous = attack_.Current();
    bool finishedThisTick = false;
    const bool attackInput = input.attack || (input.practice && input.attackHeld);
    const bool sweepInput = input.sweep || (input.practice && input.sweepHeld);
    const bool burstInput = input.burst || (input.practice && input.burstHeld);
    const bool burstHoldRepeat = input.practice && input.burstHeld && !input.burst;
    const bool burstPressed = burstInput && grounded_ && burstCooldown_ == 0 && dodge_ == 0 && hurt_ == 0
        && (!burstHoldRepeat || attack_.Current() == Move::None);
    if (burstPressed) {
        StartAttack(Move::Burst);
        if (!input.practice)
            burstCooldown_ = burstCooldownTotal_ = SkillCooldown(Skill::Burst, growth_.Rank(Skill::Burst));
        comboQueued_ = false;
        comboQueuedByHold_ = false;
    } else {
        if (input.practice && !input.attackHeld && comboQueuedByHold_) {
            comboQueued_ = false;
            comboQueuedByHold_ = false;
        }
        if (attackInput && attack_.ComboWindow()) {
            comboQueued_ = true;
            comboQueuedByHold_ = input.practice && input.attackHeld && !input.attack;
        }
        attack_.Tick();
        if (previous != Move::None && attack_.Current() == Move::None && comboQueued_) {
            StartAttack(previous == Move::Slash1 ? Move::Slash2 : Move::Slash3);
            comboQueued_ = false;
            comboQueuedByHold_ = false;
        }
        finishedThisTick = previous != Move::None && attack_.Current() == Move::None;
    }

    if (attack_.Current() == Move::None && dodge_ == 0 && hurt_ == 0) {
        if (input.move != 0) facing_ = input.move;
        if (grounded_ && input.dodge) {
            dodge_ = 32;
        } else if (grounded_ && sweepInput && sweepCooldown_ == 0
            && (!input.practice || !finishedThisTick)) {
            StartAttack(Move::Sweep);
            if (!input.practice)
                sweepCooldown_ = sweepCooldownTotal_ = SkillCooldown(Skill::Sweep, growth_.Rank(Skill::Sweep));
        } else if (grounded_ && attackInput && previous == Move::None) {
            StartAttack(Move::Slash1);
        }
    }

    if (hurt_ > 0) {
        MoveBody(dt, 0, false, platforms);
        state_ = PlayerState::Hit;
    } else if (dodge_ > 0) {
        MoveBody(dt, facing_ * 11.0f, false, platforms);
        state_ = PlayerState::Dodge;
    } else if (attack_.Current() != Move::None) {
        MoveBody(dt, 0, false, platforms);
        state_ = PlayerState::Attack;
    } else {
        MoveBody(dt, input.move * moveSpeed, input.jumpPressed, platforms);
        state_ = grounded_ ? (input.move != 0 ? PlayerState::Run : PlayerState::Idle)
            : (verticalSpeed_ > 0 ? PlayerState::Jump : PlayerState::Fall);
    }
}

bool Player::TakeHit(int damage)
{
    if (damage <= 0 || Invulnerable()) return false;
    const int minimum = damage / 4 + (damage % 4 != 0);
    if (!health_.Damage((std::max)(minimum, damage - Defense()))) {
        return false;
    }
    attack_.Start(Move::None);
    comboQueued_ = false;
    comboQueuedByHold_ = false;
    dodge_ = 0;
    hurt_ = 24;
    invulnerable_ = health_.Alive() ? 52 : 0;
    state_ = health_.Alive() ? PlayerState::Hit : PlayerState::Dead;
    return true;
}

bool Player::AwardExperience(int amount) noexcept
{
    if (!health_.Alive() || !growth_.Award(amount)) return false;
    const int previousMaximum = health_.Maximum();
    RefreshMaximumHealth();
    health_.Heal(health_.Maximum() - previousMaximum);
    return true;
}

void Player::MoveBody(float dt, float speed, bool jump, const Platforms& platforms)
{
    const float previousX = x_;
    if (jump && grounded_) {
        verticalSpeed_ = jumpSpeed;
        grounded_ = false;
    }

    const auto& ground = platforms.front();
    x_ = std::clamp(x_ + speed * dt,
        ground.left + HalfWidth, ground.right - HalfWidth);
    if (grounded_) {
        const auto supportsPlayer = [this](const Platform& platform) {
            return y_ == platform.top && Overlaps(x_, platform);
        };
        if (std::any_of(platforms.begin(), platforms.end(), supportsPlayer)) {
            return;
        }
        grounded_ = false;
    }

    verticalSpeed_ = std::max(verticalSpeed_ - gravity * dt, -maximumFallSpeed);
    const float nextY = y_ + verticalSpeed_ * dt;
    if (nextY < y_) {
        const Platform* landing = nullptr;
        for (const auto& platform : platforms) {
            if (nextY <= platform.top && platform.top <= y_) {
                const float fraction = (y_ - platform.top) / (y_ - nextY);
                const float crossingX = previousX + (x_ - previousX) * fraction;
                if (Overlaps(crossingX, platform) && Overlaps(x_, platform) &&
                    (!landing || platform.top > landing->top)) {
                    landing = &platform;
                }
            }
        }
        if (landing) {
            y_ = landing->top;
            verticalSpeed_ = 0.0f;
            grounded_ = true;
            return;
        }
    }
    y_ = nextY;
}

Stage::Stage(bool campaign, StageId id, Loadout carried, Growth growth)
    : id_(id), items_(carried), player_(Layout().startX, growth),
      monsters_{{{Layout().enemies[0].kind, Layout().enemies[0].x},
          {Layout().enemies[1].kind, Layout().enemies[1].x}}},
      region_(campaign ? Region::Field : Region::Training),
      boss_(Layout().boss, Layout().bossX, Layout().arenaGate, Layout().surfaces.front().right),
      cameraX_(Layout().startX + 2.0f)
{
    player_.ApplyEquipment(items_.equipment.Bonuses());
    player_.RestoreHealth();
}

Stage::Stage(StageId id, Loadout carried, Growth growth, const Checkpoint& checkpoint, bool cleared)
    : Stage(true, id, carried, growth)
{
    checkpoint_ = checkpoint;
    if (!cleared) return;
    player_ = Player(Layout().bossX - 1.2f, growth);
    player_.ApplyEquipment(items_.equipment.Bonuses());
    player_.RestoreHealth();
    cameraX_ = (std::min)(player_.X() + 2.0f, Layout().surfaces.front().right - 5.0f);
    for (auto& monster : monsters_) monster.TakeHit(monster.Hp().Maximum());
    boss_.MarkDefeated();
    kills_ = 3;
    region_ = Region::Cleared;
}

void Stage::Advance(double elapsed, PlayerInput input)
{
    if (practiceCleared_) return;
    pending_.move = input.move;
    pending_.jumpPressed |= input.jumpPressed;
    pending_.attack |= input.attack;
    pending_.dodge |= input.dodge;
    pending_.sweep |= input.sweep;
    pending_.burst |= input.burst;
    pending_.practice = input.practice;
    pending_.attackHeld = input.attackHeld;
    pending_.sweepHeld = input.sweepHeld;
    pending_.burstHeld = input.burstHeld;
    remaining_ += std::clamp(elapsed, 0.0, 0.25);
    // Preserve whole ticks when a frame partition lands within rounding error of the boundary.
    constexpr double roundingTolerance = 1e-12;
    while (remaining_ >= Step - roundingTolerance) {
        practiceBurstTail_ = false;
        const float dt = static_cast<float>(Step);
        auto surfaces = Layout().surfaces;
        if (region_ == Region::Field) surfaces.front().right = Layout().fieldGate;
        if (region_ == Region::Arena) surfaces.front().left = Layout().arenaGate;
        const auto previousPose = player_.State();
        const auto previousMove = player_.Swing().Current();
        const bool wasGrounded = player_.Grounded();
        player_.Update(dt, pending_, surfaces);
        const auto currentMove = player_.Swing().Current();
        practiceBurstTail_ = input.practice && input.burstHeld
            && previousMove == Move::Burst && currentMove == Move::None;
        if (currentMove != previousMove && (currentMove == Move::Sweep || currentMove == Move::Burst)) {
            if (input.practice && currentMove == Move::Burst) {
                for (auto& event : visualEvents_)
                    if (event.used && event.kind == VisualEventKind::SkillL) event.used = false;
            }
            RecordVisual(currentMove == Move::Sweep ? VisualEventKind::SkillK : VisualEventKind::SkillL,
                player_.X(), player_.Y(), 0, player_.Facing());
        }
        pending_ = {input.move, false, false, false, false, false, input.practice,
            input.attackHeld, input.sweepHeld, input.burstHeld};
        if (region_ == Region::Arena) {
            UpdateBoss(dt);
        } else {
            UpdateCombat(dt);
            if (region_ == Region::Field && kills_ == monsters_.size()) region_ = Region::Passage;
            if (region_ == Region::Passage && player_.X() >= Layout().arenaGate + Player::HalfWidth) {
                region_ = Region::Arena;
                for (auto& monster : monsters_) monster.DiscardShot();
                boss_.Enter();
                player_.RestoreHealth();
                RecordVisual(VisualEventKind::BossArrival, boss_.X(), 1.2f);
            }
        }
        remaining_ = std::max(0.0, remaining_ - Step);
        ++ticks_;
        poseTicks_ = player_.State() == previousPose ? poseTicks_ + 1 : 0;
        if (landingTicks_ > 0) --landingTicks_;
        if (!wasGrounded && player_.Grounded()) landingTicks_ = 14;
        FollowPlayer();
        if (region_ != Region::Training && (!player_.Hp().Alive() || region_ == Region::Cleared)) break;
    }
}

void Stage::FollowPlayer()
{
    constexpr float follow = 0.06f;
    const float limit = Layout().surfaces.front().right -
        (region_ == Region::Arena || region_ == Region::Cleared ? 5.0f : 8.0f);
    const float targetX = std::clamp(player_.X() + 2.0f, Layout().startX + 2.0f, limit);
    cameraX_ += (targetX - cameraX_) * follow;
    cameraY_ += (2.1f + player_.Y() * 0.55f - cameraY_) * follow;
}

void Stage::CompleteFloraPractice() noexcept
{
    if (region_ == Region::Training && floraPractice_)
        practiceCleared_ = true;
}

void Stage::UpdateCombat(float dt)
{
    const auto& ground = Layout().surfaces.front();
    const float enemyWall = region_ == Region::Field ? Layout().fieldGate : ground.right;
    for (std::size_t i = 0; i < monsters_.size(); ++i) {
        if (!MonsterActive(i)) continue;
        auto& monster = monsters_[i];
        monster.Update(dt, player_.X(), player_.Y(), player_.Hp().Alive(), ground.left, enemyWall,
            region_ == Region::Training);
    }

    auto& attack = player_.Swing();
    if (attack.Active()) {
        const auto hitbox = attack.Hitbox(player_.X(), player_.Y(), player_.Facing());
        const int damage = player_.AttackPower(attack.Data().damage);
        int experience = 0;
        for (std::size_t i = 0; i < monsters_.size(); ++i) {
            if (!MonsterActive(i)) continue;
            auto& monster = monsters_[i];
            if (monster.Hp().Alive() && hitbox.Intersects(monster.Hurtbox()) && attack.Claim(i)) {
                const int previousHp = monster.Hp().Value();
                monster.TakeHit(damage);
                RecordVisual(VisualEventKind::Hit, monster.X(), 1.05f, previousHp - monster.Hp().Value());
                if (!monster.Hp().Alive()) {
                    ++kills_;
                    CompleteFloraPractice();
                    if (ClaimReward(i)) {
                        experience += Layout().enemyExperience[i];
                        DropReward(monster.Kind(), monster.X());
                    }
                }
            }
        }
        AwardExperience(experience);
    }

    const auto hurtbox = player_.Hurtbox();
    for (std::size_t i = 0; i < monsters_.size(); ++i) {
        if (!MonsterActive(i)) continue;
        auto& monster = monsters_[i];
        if (const int damage = monster.ContactDamage(hurtbox)) DamagePlayer(damage);
        if (const int damage = monster.ProjectileDamage(dt, hurtbox, player_.Hp().Alive(), ground.left, enemyWall)) {
            DamagePlayer(damage);
        }
    }
}

void Stage::UpdateBoss(float dt)
{
    boss_.Update(dt, player_.X());
    auto& swing = player_.Swing();
    if (swing.Active() && swing.Hitbox(player_.X(), player_.Y(), player_.Facing()).Intersects(boss_.Hurtbox()) &&
        boss_.State() != BossState::Transition && swing.Claim(monsters_.size())) {
        const int previousHp = boss_.Hp().Value();
        boss_.TakeHit(player_.AttackPower(swing.Data().damage));
        RecordVisual(VisualEventKind::Hit, boss_.X(), 1.75f, previousHp - boss_.Hp().Value());
        if (!boss_.Hp().Alive()) {
            ++kills_;
            if (ClaimReward(monsters_.size())) {
                AwardExperience(Layout().bossExperience);
                DropBossReward();
            }
            region_ = Region::Cleared;
            RecordVisual(VisualEventKind::BossDefeat, boss_.X(), 1.25f);
            return;
        }
    }
    const auto hurtbox = player_.Hurtbox();
    if (const int damage = boss_.ContactDamage(hurtbox)) DamagePlayer(damage);
    if (const int damage = boss_.ProjectileDamage(dt, hurtbox)) DamagePlayer(damage);
}

bool Stage::ClaimReward(std::size_t index) noexcept
{
    if (region_ == Region::Training) return true;
    const auto bit = 1u << index;
    if (checkpoint_.rewards & bit) return false;
    checkpoint_.rewards |= bit;
    return true;
}

void Stage::AwardExperience(int amount) noexcept
{
    if (!player_.AwardExperience(amount)) return;
    levelUp_ = true;
    levelUpTick_ = ticks_;
    RecordVisual(VisualEventKind::LevelUp, player_.X(), player_.Y() + 0.8f);
}

void Stage::DamagePlayer(int damage)
{
    const int previousHp = player_.Hp().Value();
    if (player_.TakeHit(damage)) {
        RecordVisual(VisualEventKind::PlayerHit, player_.X(), player_.Y() + 1.0f,
            previousHp - player_.Hp().Value());
    }
}

void Stage::RecordVisual(VisualEventKind kind, float x, float y, int damage, int facing) noexcept
{
    visualEvents_[nextVisual_] = {kind, ticks_, x, y, damage, true, facing};
    nextVisual_ = (nextVisual_ + 1) % visualEvents_.size();
}

ItemNotice Stage::Notice() const noexcept
{
    return ticks_ - notice_.tick < 360 ? notice_ : ItemNotice{};
}

bool Stage::SpawnDrop(ItemStack item, float x, float y, bool bossReward)
{
    auto& drops = checkpoint_.drops;
    const auto slot = std::find_if(drops.begin(), drops.end(), [](const WorldDrop& drop) { return drop.item.Empty(); });
    if (slot == drops.end()) {
        SetNotice(ItemResult::GroundFull);
        return false;
    }
    *slot = {item, x, y, bossReward};
    return true;
}

void Stage::DropReward(EnemyKind kind, float x)
{
    constexpr ItemId gear[]{ItemId::IronSword, ItemId::LeatherArmor, ItemId::CopperRing,
        ItemId::RunedBlade, ItemId::GuardMail, ItemId::ThornCharm};
    const auto index = static_cast<std::size_t>(kind);
    SpawnDrop({ItemId::Gold, static_cast<unsigned>(12 + index * 4)}, x - 0.56f, 0.22f);
    SpawnDrop({gear[index], 1}, x, 0.31f);
    SpawnDrop({index >= 3 ? ItemId::GreaterPotion : ItemId::Potion, 1}, x + 0.56f, 0.22f);
}

void Stage::DropBossReward()
{
    constexpr ItemId gear[]{ItemId::EclipseBlade, ItemId::RegentPlate, ItemId::CrownSeal};
    const auto index = static_cast<std::size_t>(boss_.Kind());
    SpawnDrop({ItemId::Gold, static_cast<unsigned>(50 + index * 20)}, boss_.X() - 0.63f, 0.28f, true);
    SpawnDrop({gear[index], 1}, boss_.X(), 0.39f, true);
    SpawnDrop({ItemId::GreaterPotion, 2}, boss_.X() + 0.63f, 0.28f, true);
}

void Stage::PickUp()
{
    if (!player_.Hp().Alive()) return;
    ItemStack picked;
    unsigned count = 0;
    bool blocked = false;
    for (auto& drop : checkpoint_.drops) {
        if (drop.item.Empty()) continue;
        const bool inReach = std::abs(drop.x - player_.X()) <= 1.8f && std::abs(drop.y - player_.Y()) <= 1.15f;
        if (!inReach && !(drop.bossReward && region_ == Region::Cleared)) continue;
        if (Describe(drop.item.id).kind == ItemKind::Currency) {
            if (UINT64_MAX - items_.gold < drop.item.quantity) {
                blocked = true;
                continue;
            }
            items_.gold += drop.item.quantity;
        } else if (!items_.inventory.Add(drop.item)) {
            blocked = true;
            continue;
        }
        if (picked.Empty() || Describe(drop.item.id).kind >= ItemKind::Weapon) picked = drop.item;
        ++count;
        drop = {};
    }
    if (blocked) SetNotice(ItemResult::BagFull, picked);
    else if (count) SetNotice(ItemResult::PickedUp, picked);
    else SetNotice(ItemResult::NoNearby);
}

void Stage::ActivateInventorySlot(std::size_t slot)
{
    if (!player_.Hp().Alive()) return;
    if (slot >= Inventory::Capacity) {
        const auto index = slot - Inventory::Capacity;
        if (index >= Equipment::Capacity) return;
        const auto id = items_.equipment.Slots()[index];
        if (id == ItemId::None) return;
        if (items_.equipment.Unequip(items_.inventory, index)) {
            player_.ApplyEquipment(items_.equipment.Bonuses());
            SetNotice(ItemResult::Unequipped, {id, 1});
        } else {
            SetNotice(ItemResult::BagFull);
        }
        return;
    }
    const auto stack = items_.inventory.Slots()[slot];
    if (stack.Empty()) return;
    const auto& item = Describe(stack.id);
    if (item.kind == ItemKind::Potion) {
        if (player_.Heal(item.heal)) {
            items_.inventory.Remove(slot, 1);
            SetNotice(ItemResult::Consumed, {stack.id, 1});
        } else {
            SetNotice(ItemResult::HealthFull);
        }
    } else if (items_.equipment.Equip(items_.inventory, slot)) {
        player_.ApplyEquipment(items_.equipment.Bonuses());
        SetNotice(ItemResult::Equipped, {stack.id, 1});
    }
}

void Stage::DiscardInventorySlot(std::size_t slot)
{
    if (!player_.Hp().Alive() || slot >= Inventory::Capacity) return;
    const auto item = items_.inventory.Slots()[slot];
    if (item.Empty()) return;
    // Leave room for the nine encounter rewards even after repeated discards.
    const auto& drops = checkpoint_.drops;
    if (std::count_if(drops.begin(), drops.end(), [](const WorldDrop& d) { return d.item.Empty(); }) <= 9) {
        SetNotice(ItemResult::GroundFull);
        return;
    }
    float top = 0;
    for (const auto& platform : Layout().surfaces) {
        if (player_.X() >= platform.left && player_.X() <= platform.right && platform.top <= player_.Y()) {
            top = (std::max)(top, platform.top);
        }
    }
    if (SpawnDrop(item, player_.X(), top + 0.22f)) {
        items_.inventory.Remove(slot, item.quantity);
        SetNotice(ItemResult::Discarded, item);
    }
}
