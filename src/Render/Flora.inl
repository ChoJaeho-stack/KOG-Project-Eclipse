namespace {
// Dedicated Flora shader layout. The Knight's sprite batch keeps its own constants and shaders.
enum class FloraShape { Image, Circle, Ray, Butterfly, Petal, Glint, FlexibleBody, Backdrop };
struct FloraQuad {
    std::array<float,4> position;
    std::array<float,4> transform;
    std::array<float,4> uv;
    std::array<float,4> style;
};
constexpr unsigned FloraCapacity = 40;
static_assert(sizeof(FloraQuad) == 64);

struct FloraBatch {
    float cameraX, cameraY, sx, sy;
    std::array<FloraQuad,FloraCapacity> quads{};
    UINT count = 0;

    void Add(float x, float y, float width, float height, float angle, float alpha,
        FloraShape shape, float phase, float highlight, unsigned color,
        std::array<float,4> uv = {}) noexcept
    {
        if (alpha < .012f || count >= quads.size()) return;
        quads[count++] = {{(x-cameraX)*sx, (y-cameraY)*sy, sx, sy},
            {width*.5f, height*.5f, angle, alpha}, uv,
            {static_cast<float>(shape), phase, highlight, static_cast<float>(color)}};
    }
};

void AddFloraIdleAura(FloraBatch& batch, float x, float y, float t, bool low, float auraScale)
{
    const float pulse = .5f + .5f * std::sin(t*2.1f);
    const auto emit = [&](float px, float py, float w, float h, float angle, float alpha,
        FloraShape shape, float phase, float highlight, unsigned color) {
        batch.Add(x + (px - x) * auraScale, y + (py - y) * auraScale,
            w * auraScale, h * auraScale, angle, alpha, shape, phase, highlight, color);
    };
    emit(x,y+.11f,3.38f+.10f*pulse,.76f,0,.87f,FloraShape::Circle,t*.85f,.94f,0);
    for (unsigned i = 0; i < (low ? 3u : 5u); ++i) {
        const float phase = i * 1.327f;
        const float flow = t * (.68f + .10f*i) + phase;
        const float rise = flow - std::floor(flow);
        const float spread = .94f + .35f * std::cos(t*.72f + phase);
        const float side = i % 2 ? -1.0f : 1.0f;
        const float power = std::sin(rise*3.141593f);
        emit(x+side*spread,y+.30f+rise*2.14f,.14f+.09f*power,.46f+.57f*power,
            -.05f*side,.80f*power,FloraShape::Ray,flow*2.3f,.94f,i < 2 ? 0 : i-1);
    }
    for (unsigned i = 0; i < (low ? 2u : 3u); ++i) {
        const float orbit = t*(.83f+.13f*i) + i*2.10f;
        const float side = i % 2 ? -1.0f : 1.0f;
        emit(x+side*(1.31f+.30f*std::cos(orbit)),y+1.51f+.72f*std::sin(orbit+i*.43f),
            .41f+.05f*std::sin(orbit+.9f),.35f,.22f*std::sin(orbit),.87f,
            FloraShape::Butterfly,t*(11+1.6f*i)+i,.82f,i ? 1 : 0);
    }
    for (unsigned i = 0; i < (low ? 5u : 8u); ++i) {
        const float phase = t*(.24f+.045f*(i%4)) + i*.317f;
        const float lift = phase-std::floor(phase);
        const float phaseAngle = 6.283185f*lift + i*1.85f;
        const float side = i%2 ? -1.0f : 1.0f;
        const float power = std::sin(lift*3.141593f);
        emit(x+side*(.67f+.82f*lift+.25f*std::sin(phaseAngle)),y+.20f+2.43f*lift,
            .20f+.07f*power,.19f,.83f*phaseAngle,.92f*power,
            FloraShape::Petal,phaseAngle,.78f,i == 5 ? 3 : i%3 == 0 ? 1 : 0);
    }
    for (unsigned i = 0; i < (low ? 6u : 10u); ++i) {
        const float offset = i*1.183f;
        const float pulseAt = t*(2.3f+.135f*i)+offset;
        const float twinkle = .2f+.8f*(.5f+.5f*std::sin(pulseAt));
        const float side = i%2 ? -1.0f : 1.0f;
        const float height = .25f+.47f*(i%5)+.14f*std::cos(t*.91f+offset);
        const float size = .19f+.23f*twinkle;
        emit(x+side*(.91f+.43f*std::sin(t*.68f+offset)),y+height,
            size,size*1.2f,pulseAt*.27f,.93f*twinkle,FloraShape::Glint,pulseAt,.91f,i%5 < 2 ? 0 : i%5-1);
    }
}

void AddFloraBurstAura(FloraBatch& batch, float x, float y, float facing, float time,
    int elapsed, int startup, int total)
{
    startup = (std::max)(1,startup);
    total = (std::max)(1,total);
    const bool charging = elapsed < startup;
    const float t = charging ? static_cast<float>(elapsed)/startup
        : std::clamp(static_cast<float>(elapsed-startup)/(std::max)(1,total-startup),0.0f,1.0f);
    const float intensity = charging ? .30f+.68f*t : .96f*(1-t);
    const float width = charging ? 3.05f-.90f*t : 2.32f+2.30f*t;
    const float center = x + (charging ? 0 : .82f*t*facing);
    batch.Add(center,y+.13f,width,.58f+.28f*t,0,intensity,FloraShape::Circle,time*(charging?3.2f:1.6f),1.1f,0);
    for (unsigned i=0;i<6;++i) {
        const float angle = time*2.8f+i*1.047198f;
        const float distance = charging ? 1.90f-1.48f*t : .38f+2.65f*t;
        batch.Add(center+std::cos(angle)*distance,y+1.08f+.52f*std::sin(angle)+.78f*t,
            .28f+.18f*t,.48f+.34f*t,angle,intensity,FloraShape::Glint,angle,1.05f,i%3==0?1:0);
    }
}

void AddFloraDodgeAura(FloraBatch& batch, float x, float y, float facing, float time, unsigned ticks)
{
    const float t = std::clamp(static_cast<float>(ticks)/38,0.0f,1.0f);
    for (unsigned i=0;i<5;++i) {
        const float distance = .31f*i + .85f*t;
        batch.Add(x-distance*facing,y+.35f+.16f*i+.16f*std::sin(time*8+i),
            .29f,.22f,-facing*(.27f+.41f*i),.83f*(1-t),FloraShape::Petal,time,.98f,i == 3 ? 1 : 0);
    }
}

enum class FloraFrame : unsigned {
    Base, Aura, Idle, IdlePower, Run, Jump, Land, Attack, Strong, Charge, Ultimate, Portrait
};

struct FloraRegistration {
    int width, height; // Size within the atlas cell, preserving the source aspect ratio
    float feetX, feetY, worldHeight;
};

constexpr FloraRegistration floraFrames[]{
    {339, 508, .59f, .986f, 2.48f}, // base
    {508, 464, .50f, .880f, 2.96f}, // separate body aura
    {508, 464, .55f, .910f, 2.66f},
    {508, 464, .55f, .910f, 2.66f},
    {508, 339, .54f, .880f, 2.38f},
    {508, 339, .56f, .890f, 2.36f},
    {508, 339, .63f, .900f, 2.33f},
    {508, 339, .375f, .900f, 2.40f},
    {508, 339, .405f, .920f, 2.48f},
    {508, 339, .53f, .920f, 2.50f},
    {508, 339, .57f, .920f, 2.53f},
    {508, 339, .50f, .50f, 0},
};

std::array<float, 4> FloraUv(FloraFrame frame, bool flip) noexcept
{
    const auto index = static_cast<unsigned>(frame);
    const auto& f = floraFrames[index];
    const float x = static_cast<float>(512 * (index % 4) + (512 - f.width) / 2);
    const float y = static_cast<float>(512 * (index / 4) + (512 - f.height) / 2);
    const float w = static_cast<float>(f.width);
    return {{(x + (flip ? w : 0)) / 2048, y / 1536,
        (flip ? -w : w) / 2048, static_cast<float>(f.height) / 1536}};
}
}

bool Renderer::FloraAvailable()
{
    if (!triedFlora_) {
        triedFlora_ = true;
        if (!assets_.empty()) LoadPngTexture(device_.Get(), assets_ / L"flora_processed" / L"flora_atlas.png",
            2048, 1536, floraAtlas_);
    }
    return floraAtlas_ != nullptr;
}

bool Renderer::SelectFlora(bool enabled)
{
    if (enabled && !FloraAvailable()) return false;
    floraSelected_ = enabled;
    floraStage_ = nullptr;
    return true;
}

void Renderer::DrawFlora(const Stage& stage, const StageArt& art, bool title, float terminalSeconds,
    const LHighlightOverride* lHighlight)
{
    const auto& player = stage.GetPlayer();
    const auto& swing = player.Swing();
    const auto state = player.State();
    const unsigned tick = stage.ElapsedTicks();
    const unsigned pose = stage.PoseTicks();
    const bool flip = !title && player.Facing() < 0;
    const float direction = flip ? -1.0f : 1.0f;
    const float time = title ? floraPreviewSeconds_ : static_cast<float>(tick) / 120.0f;
    const float breath = std::sin(time * 2.65f);
    float lean = 0, rise = 0, scale = 1, reach = 0;
    const auto smooth = [](float value) {
        value = std::clamp(value, 0.0f, 1.0f);
        return value * value * (3.0f - 2.0f * value);
    };
    const auto applyBurstPose = [&](float t) {
        const float arc = std::sin(t * 3.141593f);
        const float chargeEnd = static_cast<float>(Describe(Move::Burst).startup)
            / static_cast<float>(Describe(Move::Burst).total);
        const float expansion = smooth((t - chargeEnd) / (1.0f - chargeEnd));
        // The charge-to-blast pose transform changes continuously at the sprite
        // frame boundary; the eased scale/rise/lean avoids a one-tick size pop.
        lean = arc * (.045f - .090f * expansion);
        rise = arc * (-.055f + .205f * expansion);
        scale += arc * (-.019f + .065f * expansion);
    };
    const bool practiceBurstTail = !title && stage.PracticeBurstTail();
    const bool practiceLHighlight = !title && lHighlight && lHighlight->active;
    FloraFrame frame = FloraFrame::Base;
    if (!title) {
        if (practiceLHighlight) {
            const auto& burst = Describe(Move::Burst);
            const int elapsed = std::clamp(static_cast<int>(std::lround(lHighlight->age / Stage::Step)), 0, burst.total);
            const float t = std::clamp(lHighlight->age / (burst.total * static_cast<float>(Stage::Step)), 0.0f, 1.0f);
            frame = elapsed < burst.startup ? FloraFrame::Charge : FloraFrame::Ultimate;
            applyBurstPose(t);
        } else if (practiceBurstTail) {
            // Hold the final L pose through the one-tick repeat cadence gap.
            // This keeps the rendered pose on the L track instead of briefly
            // selecting the idle sprite before the next charge begins.
            constexpr float finalT = 48.0f / 49.0f;
            frame = FloraFrame::Ultimate;
            applyBurstPose(finalT);
        } else if (state == PlayerState::Attack) {
            const float t = std::clamp(static_cast<float>(swing.Age()) / (std::max)(1, swing.Data().total), 0.0f, 1.0f);
            const float arc = std::sin(t * 3.141593f);
            if (swing.Current() == Move::Burst) {
                const bool charging = swing.Age() < swing.Data().startup;
                frame = charging ? FloraFrame::Charge : FloraFrame::Ultimate;
                applyBurstPose(t);
            } else {
                frame = swing.Current() == Move::Sweep ? FloraFrame::Strong : FloraFrame::Attack;
                lean = -.11f * arc;
                reach = .21f * arc * direction;
                rise -= .045f * arc;
            }
        } else if (state == PlayerState::Jump || state == PlayerState::Fall) {
            frame = FloraFrame::Jump;
            lean = std::clamp(player.VerticalSpeed() * .011f, -.10f, .10f);
            rise += .065f;
        } else if (stage.LandingTicks()) {
            frame = FloraFrame::Land;
            scale -= .03f * static_cast<float>(stage.LandingTicks()) / 14;
        } else if (state == PlayerState::Run) {
            frame = FloraFrame::Run;
            const float stride = std::sin(static_cast<float>(pose) * .25f);
            lean = -.044f + stride * .030f;
            rise = .045f + .045f * stride;
            reach = .04f * stride * direction;
        } else if (state == PlayerState::Dodge) {
            frame = FloraFrame::Run;
            lean = -.15f;
            scale -= .055f;
        } else if (state == PlayerState::Hit) {
            lean = .12f * (1 - (std::min)(pose, 22u) / 22.0f);
            reach = -.10f * direction;
        } else if (state == PlayerState::Dead) {
            const float fall = std::clamp(terminalSeconds * 3.0f, 0.0f, 1.0f);
            lean = .88f * fall;
            reach = -.42f * fall * direction;

        }
    }

    const auto selection = static_cast<unsigned>(frame);
    if (title || floraStage_ != &stage || tick < floraDrawTick_) {
        floraStage_ = &stage;
        floraFrame_ = floraPrevious_ = selection;
        floraBlendTick_ = tick;
    } else if (floraFrame_ != selection) {
        floraPrevious_ = floraFrame_;
        floraFrame_ = selection;
        floraBlendTick_ = tick;
    }
    floraDrawTick_ = tick;
    const float fade = std::clamp(static_cast<float>(tick - floraBlendTick_ + 1) / 7, 0.0f, 1.0f);
    const float sx = 1 / art.halfWidth, sy = 2 / art.span;
    const float x = player.X(), y = player.Y();
    // The atlas includes a few transparent edge pixels; 72% quad height yields
    // roughly 70% visible character height while keeping the hair in frame.
    const float displayHeight = art.span * .72f;
    const float auraScale = displayHeight / floraFrames[static_cast<unsigned>(FloraFrame::Base)].worldHeight;
    FloraBatch auraBatch{art.cameraX,art.cameraY,sx,sy};
    FloraBatch characterBatch{art.cameraX,art.cameraY,sx,sy};
    const auto add = [&](FloraFrame poseFrame, float fx, float fy, float size, float angle,
        float alpha, bool mirror) {
        if (alpha < .01f) return;
        const auto& anchor = floraFrames[static_cast<unsigned>(poseFrame)];
        // Keep every full-body pose at the same viewport-relative scale while
        // retaining the source aspect ratio and its registered foot pivot.
        const float h = displayHeight * size;
        const float w = h * static_cast<float>(anchor.width) / anchor.height;
        const float dx = (.5f - anchor.feetX) * w * (mirror ? -1 : 1);
        const float dy = (anchor.feetY - .5f) * h;
        const float c = std::cos(angle), s = std::sin(angle);
        const auto material = poseFrame == FloraFrame::Aura ? FloraShape::Backdrop
            : FloraShape::Image;
        characterBatch.Add(fx+dx*c-dy*s,fy+dx*s+dy*c,w,h,angle,alpha,
            material,time,0,0,FloraUv(poseFrame,mirror));
    };
    if (player.Hp().Alive()) {
        if (practiceLHighlight) {
            const auto& burst = Describe(Move::Burst);
            const int elapsed = std::clamp(static_cast<int>(std::lround(lHighlight->age / Stage::Step)), 0, burst.total);
            AddFloraBurstAura(auraBatch,x,y,direction,lHighlight->time,elapsed,burst.startup,burst.total);
        } else if (title || (state == PlayerState::Idle && !practiceBurstTail) || state == PlayerState::Run
            || state == PlayerState::Jump || state == PlayerState::Fall) {
            const float motion = std::sin(time * 1.75f);
            add(FloraFrame::Aura,x+.036f*motion,y,1.10f+.036f*motion,.018f*motion,.58f+.05f*breath,false);
            AddFloraIdleAura(auraBatch,x,y,time,graphicsQuality_ == GraphicsQuality::Low,auraScale);
        } else if (swing.Current() == Move::Burst) {
            AddFloraBurstAura(auraBatch,x,y,direction,time,swing.Age(),swing.Data().startup,swing.Data().total);
        } else if (state == PlayerState::Dodge) {
            AddFloraDodgeAura(auraBatch,x,y,direction,time,pose);
        }
        const auto notice = stage.Notice();
        if (!title && notice.result == ItemResult::Consumed && tick - notice.tick < 86) {
            const float progress = static_cast<float>(tick-notice.tick) / 86;
            for (unsigned i=0;i<4;++i)
                auraBatch.Add(x+std::cos(time*4+i*1.57f)*(.54f+.61f*progress),
                    y+.24f+.30f*i+1.1f*progress,.30f,.39f,time+i,.82f*(1-progress),
                    FloraShape::Glint,time,1.13f,i%2 ? 2 : 1);
        }
    }
    if (floraPrevious_ != selection && fade < 1) {
        add(static_cast<FloraFrame>(floraPrevious_), x + reach, y + rise, scale, lean * direction,
            1 - fade, flip);
        add(frame, x + reach, y + rise, scale, lean * direction, fade, flip);
    } else {
        add(frame, x + reach, y + rise, scale, lean * direction, 1, flip);
    }
#ifdef ECLIPSE_VERIFY_STAGE
    testFloraFrame_ = selection;
    testFloraPrevious_ = floraPrevious_;
    testFloraCharacterQuads_ = characterBatch.count;
    testFloraTransform_ = {x + reach, y + rise, displayHeight * scale, scale};
    testFloraFade_ = fade;
#endif
    auto* target = SceneTarget();
    context_->OMSetRenderTargets(1,&target,nullptr);
    context_->OMSetBlendState(spriteBlend_.Get(),nullptr,0xffffffffu);
    context_->IASetInputLayout(nullptr);
    context_->VSSetShader(floraVs_.Get(),nullptr,0);
    context_->PSSetShader(floraPs_.Get(),nullptr,0);
    context_->VSSetConstantBuffers(11,1,floraConstants_.GetAddressOf());
    context_->PSSetSamplers(0,1,overlaySampler_.GetAddressOf());
    context_->PSSetShaderResources(0,1,floraAtlas_.GetAddressOf());
    // Separate uploads and draws keep atmosphere behind the crisp character sprite.
    if (auraBatch.count) {
        context_->UpdateSubresource(floraConstants_.Get(),0,nullptr,auraBatch.quads.data(),0,0);
        context_->DrawInstanced(6,auraBatch.count,0,0);
    }
    if (characterBatch.count) {
        context_->UpdateSubresource(floraConstants_.Get(),0,nullptr,characterBatch.quads.data(),0,0);
        context_->DrawInstanced(6,characterBatch.count,0,0);
    }
    ID3D11ShaderResourceView* none = nullptr;
    context_->PSSetShaderResources(0,1,&none);
    context_->OMSetBlendState(nullptr,nullptr,0xffffffffu);
    context_->OMSetRenderTargets(1,&target,SceneDepth());
    context_->IASetInputLayout(inputLayout_.Get());
}

void Renderer::DrawFloraPortrait(PanelRect rect, bool closeUp)
{
    if (!floraAtlas_ || rect.width <= 0 || rect.height <= 0) return;
    std::array<EffectQuad, MagicCapacity> batch{};
    const float sx = 2 / viewport_.Width, sy = 2 / viewport_.Height;
    auto uv = FloraUv(FloraFrame::Portrait, false);
    if (closeUp) {
        uv[0] += uv[2] * .39f;
        uv[1] += uv[3] * .045f;
        uv[2] *= .32f;
        uv[3] *= .48f;
    }
    batch[0] = {{(rect.x + rect.width * .5f) * sx - 1, 1 - (rect.y + rect.height * .5f) * sy, sx, sy},
        {rect.width * .5f, rect.height * .5f, 0, 1}, uv};
    DrawSprites(floraAtlas_.Get(), batch.data(), 1);
}
