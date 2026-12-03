
struct EffectQuad {
    std::array<float, 4> position; // center and projected scale per world unit
    std::array<float, 4> transform; // half-size, rotation, opacity
    std::array<float, 4> uv;
};
constexpr unsigned MagicCapacity = 16;
static_assert(sizeof(EffectQuad) == 48);

namespace {
// Keep the atlas order synchronized with prepare-magic-effects.mjs.
enum class Magic { Sparkle, Butterfly, Ribbon, Run, Jump, Land, L, Basic, Strong, Shield, Heal, Ultimate };

float MagicFade(float t, float rise = .15f) noexcept
{
    return std::clamp(t / rise, 0.0f, 1.0f) * (1 - t * t);
}
}

void Renderer::DrawMagic(const Stage& stage, const StageArt& art)
{
    if (!triedMagic_) {
        triedMagic_ = true;
        LoadPngTexture(device_.Get(), assets_ / L"effects_processed" / L"pink_magic_atlas.png", 1536, 1152, magicAtlas_);
    }
    if (!magicAtlas_) return;
    const auto& player = stage.GetPlayer();
    if (!player.Hp().Alive()) return;
    const float x = player.X(), y = player.Y(), facing = static_cast<float>(player.Facing());
    const float sx = 1 / art.halfWidth, sy = 2 / art.span;
    const auto tick = stage.ElapsedTicks();
    const bool low = graphicsQuality_ == GraphicsQuality::Low;
    std::array<EffectQuad, MagicCapacity> batch{};
    unsigned count = 0;
    const auto add = [&](Magic kind, float wx, float wy, float width, float height,
        float angle, float alpha, bool flip = false) {
        if (count == batch.size() || alpha < .012f || !art.Visible(wx, wy, width, height)) return;
        const auto cell = static_cast<unsigned>(kind);
        constexpr float inset = 2.0f, extent = 380.0f;
        const float left = (384.0f * (cell % 4) + inset) / 1536.0f;
        const float top = (384.0f * (cell / 4) + inset) / 1152.0f;
        const float u = extent / 1536.0f;
        batch[count++] = {{(wx - art.cameraX) * sx, (wy - art.cameraY) * sy, sx, sy},
            {width * .5f, height * .5f, angle, alpha},
            {left + (flip ? u : 0), top, flip ? -u : u, extent / 1152.0f}};
    };
    const auto phase = [](unsigned age, unsigned duration) {
        return std::clamp(static_cast<float>(age) / duration, 0.0f, 1.0f);
    };
    const auto state = player.State();
    if (state == PlayerState::Idle && player.Grounded()) {
        const float idle = phase(tick % 300, 300);
        const float drift = std::sin(idle * 6.283185f);
        add(Magic::Sparkle, x - .75f * facing, y + .8f + .22f * drift,
            .92f, .92f, idle * .5f, .62f * MagicFade(idle));
        if (!low || tick % 600 >= 300)
            add(Magic::Butterfly, x + (.86f + .30f * idle) * facing, y + 1.12f + .38f * idle,
                .70f + .15f * idle, .70f, .20f * drift, .73f * MagicFade(idle), facing < 0);
    }
    if (state == PlayerState::Run && player.Grounded()) {
        const unsigned cadence = low ? 32u : 25u;
        const float t = phase(stage.PoseTicks() % cadence, cadence);
        add(Magic::Run, x - (.80f + .55f * t) * facing, y + .20f + .14f * t,
            1.55f + .50f * t, .75f, .14f * facing, .82f * MagicFade(t, .23f), facing < 0);
        const float ribbon = phase(stage.PoseTicks() % (cadence * 2), cadence * 2);
        add(Magic::Ribbon, x - (.78f + .52f * ribbon) * facing, y + .70f + .19f * ribbon,
            1.40f + .45f * ribbon, .88f, (.25f - .48f * ribbon) * facing,
            .60f * MagicFade(ribbon), facing < 0);
    }
    if (state == PlayerState::Jump) {
        const float t = phase(stage.PoseTicks(), 44);
        add(Magic::Jump, x - .23f * facing, y + .12f + .66f * t,
            1.12f + .35f * t, 1.38f + .43f * t, .16f * t * facing, .85f * MagicFade(t));
    }
    if (stage.LandingTicks()) {
        const float t = phase(14 - stage.LandingTicks(), 14);
        add(Magic::Land, x, y + .11f, 1.25f + 2.3f * t, .59f - .23f * t,
            0, .95f * (1 - t));
    }
    if (state == PlayerState::Dodge) {
        const float t = phase(stage.PoseTicks(), 22);
        add(Magic::Shield, x - .32f * facing, y + .77f, 1.53f + .43f * t, 1.57f + .34f * t,
            -.24f * t * facing, .51f * MagicFade(t, .23f), facing < 0);
        add(Magic::Ribbon, x - (.76f + .64f * t) * facing, y + .42f,
            1.28f + .63f * t, .80f, -.21f * facing, .68f * MagicFade(t), facing < 0);
    }
    const auto& swing = player.Swing();
    if (swing.Current() >= Move::Slash1 && swing.Current() <= Move::Slash3) {
        const float t = phase(static_cast<unsigned>(swing.Age()), static_cast<unsigned>(swing.Data().total));
        const bool finisher = swing.Current() == Move::Slash3;
        const float angle = swing.Current() == Move::Slash2 ? -.45f + .75f * t : .48f - .88f * t;
        add(Magic::Basic, x + (1.03f + .62f * t) * facing, y + .73f + .23f * t,
            (finisher ? 1.95f : 1.47f) + .57f * t, 1.17f + .46f * t,
            angle * facing, .94f * MagicFade(t, .23f), facing < 0);
    }
    for (const auto& event : stage.VisualEvents()) {
        if (!event.used || (event.kind != VisualEventKind::SkillK && event.kind != VisualEventKind::SkillL)) continue;
        const float direction = static_cast<float>(event.facing);
        const auto age = tick - event.tick;
        if (event.kind == VisualEventKind::SkillK) {
            const float t = phase(age, 43);
            add(Magic::Strong, event.x + (1.34f + 1.05f * t) * direction, event.y + .86f,
                2.5f + 1.55f * t, 1.65f + .70f * t, (.44f - .75f * t) * direction,
                .96f * MagicFade(t, .20f), direction < 0);
        } else {
            const float t = phase(age, 125);
            add(Magic::L, event.x + .38f * direction, event.y + .31f + .18f * t,
                2.70f + 1.68f * t, 1.21f + .68f * t, .19f * t * direction,
                .77f * MagicFade(t, .15f), direction < 0);
            if (age >= 12) {
                const float burst = phase(age - 12, 107);
                add(Magic::Ultimate, event.x + (2.0f + 1.76f * burst) * direction, event.y + 1.21f + .65f * burst,
                    3.8f + 3.2f * burst, 2.85f + 1.60f * burst, (.17f - .43f * burst) * direction,
                    .94f * MagicFade(burst, .14f), direction < 0);
            }
        }
    }
    const auto notice = stage.Notice();
    if (notice.result == ItemResult::Consumed) {
        const float t = phase(tick - notice.tick, 87);
        add(Magic::Heal, x, y + .45f + 1.28f * t, 1.35f + .78f * t, 1.55f + .64f * t,
            -.21f + .40f * t, .77f * MagicFade(t, .17f));
    }
    DrawSprites(magicAtlas_.Get(), batch.data(), count);
}

void Renderer::DrawSprites(ID3D11ShaderResourceView* texture, const EffectQuad* batch, UINT count)
{
    if (!count) return;
    auto* target = SceneTarget();
    context_->OMSetRenderTargets(1, &target, nullptr);
    context_->OMSetBlendState(spriteBlend_.Get(), nullptr, 0xffffffffu);
    context_->IASetInputLayout(nullptr);
    context_->VSSetShader(magicVs_.Get(), nullptr, 0);
    context_->PSSetShader(magicPs_.Get(), nullptr, 0);
    context_->UpdateSubresource(magicConstants_.Get(), 0, nullptr, batch, 0, 0);
    context_->VSSetConstantBuffers(10, 1, magicConstants_.GetAddressOf());
    context_->PSSetSamplers(0, 1, overlaySampler_.GetAddressOf());
    context_->PSSetShaderResources(0, 1, &texture);
    context_->DrawInstanced(6, count, 0, 0);
    ID3D11ShaderResourceView* none = nullptr;
    context_->PSSetShaderResources(0, 1, &none);
    context_->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    context_->OMSetRenderTargets(1, &target, SceneDepth());
    context_->IASetInputLayout(inputLayout_.Get());
}
