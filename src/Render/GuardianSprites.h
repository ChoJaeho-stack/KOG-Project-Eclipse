#pragma once
#include "EnemySprites.h"

namespace GuardianAnimation {
inline constexpr unsigned Idle=0, Move=7, Attack=15, Hit=23, Death=31, Ranged=39, Awaken=47, Shadow=55, Count=56;

inline unsigned Frame(const Boss& boss,unsigned ticks,float terminalSeconds=0,bool restored=false) noexcept
{
    const auto part=[](unsigned age,unsigned duration,unsigned count){
        return (std::min)(age,duration-1)*count/duration;
    };
    const unsigned age=boss.StateAge();
    const unsigned duration=(std::max)(1u,age+static_cast<unsigned>((std::max)(0,boss.TicksLeft())));
    const unsigned attack = boss.UsesProjectiles() ? Ranged : Attack;
    switch(boss.State()) {
    case BossState::Dead:
        return Death+(restored ? 7u : part(age+static_cast<unsigned>(120*std::clamp(terminalSeconds,0.f,1.f)),68,8));
    case BossState::Transition: return Awaken+part(age,duration,8);
    case BossState::Tell: return attack+part(age,duration,4);
    case BossState::Active:
        if(boss.AttackPattern()==Pattern::Charge) return Move+(age/5)%8;
        if(boss.AttackPattern()==Pattern::Area) return Attack+5+part(age,duration,2);
        return attack+4+part(age,duration,2);
    default: break;
    }
    if(boss.HitAge()<24) {
        // A short render-only hold on impact; the FSM continues advancing.
        const unsigned motion=boss.HitAge()<4 ? 0 : boss.HitAge()-4;
        return Hit+(motion*8)/20;
    }
    if(boss.State()==BossState::Recovery) return attack+6+part(age,duration,2);
    if(boss.State()==BossState::Pursuit && boss.Moving()) return Move+(age/8)%8;
    return Idle+(ticks/13)%7;
}
}

class GuardianSprites {
public:
    bool Load(ID3D11Device* device,const std::filesystem::path& path) noexcept {
        return atlas_.Load(device,path,L"boss_atlas.png",L"boss_atlas.bin","EBO1",GuardianAnimation::Count);
    }
    bool Ready() const noexcept { return atlas_.Ready(); }
    bool Prepare(ID3D11DeviceContext* context,const Stage& stage,const StageArt& art,float terminal) noexcept
    {
        const auto& boss=stage.GetBoss();
        if (!atlas_.Ready() || !context) return false;
        if (!art.Visible(boss.X(),1.45f,4.0f,2.0f)) return atlas_.Upload(context,nullptr,0);
        const float x=boss.X()-art.cameraX,y=-art.cameraY,sx=1/art.halfWidth,sy=2/art.span;
        const unsigned frame=GuardianAnimation::Frame(boss,stage.ElapsedTicks(),terminal,
            stage.Area()==Region::Cleared && stage.ElapsedTicks()==0);
        auto shadow=atlas_.Quad(GuardianAnimation::Shadow,x,y,1,sx,sy);
        shadow.rect[0]-=shadow.rect[2]*.72f;
        shadow.rect[2]*=2.44f;
        const auto sprite=atlas_.Quad(frame,x,y,boss.VisualFacing(),sx,sy);
        const float phaseTint = boss.State()==BossState::Transition ? float(boss.Phase()) : 0.0f;
        const SpriteAtlasBatch::Instance instances[]{
            {shadow.rect,shadow.uv,{0,0,0,.82f}},
            {sprite.rect,sprite.uv,{phaseTint,0,0,1}}};
        return atlas_.Upload(context,instances,std::size(instances));
    }
    void Draw(ID3D11DeviceContext* context) const noexcept { atlas_.Draw(context); }
private:
    SpriteAtlasBatch atlas_;
};
