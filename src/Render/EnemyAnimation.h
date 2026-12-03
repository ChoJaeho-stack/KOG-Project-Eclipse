#pragma once
#include "PlayerAnimation.h"

namespace EnemyAnimation {
inline constexpr unsigned RaiderStart=0, MageStart=42, Shadow=82, FrameCount=83;
struct Pose {
    unsigned frame;
    float ground;
    bool corpse;
};

inline bool Supported(EnemyKind kind) noexcept { return kind==EnemyKind::Melee || kind==EnemyKind::Ranged; }

inline Pose Frame(const Monster& enemy,unsigned worldTicks,float terminalSeconds=0,bool settled=false) noexcept
{
    const bool mage=enemy.Kind()==EnemyKind::Ranged;
    const unsigned start=mage ? MageStart : RaiderStart;
    const unsigned age=enemy.StateAge();
    const unsigned span=(std::max)(1u,enemy.StateDuration());
    const auto portion=[](unsigned ticks,unsigned duration,unsigned count) {
        return (std::min)(ticks,duration-1)*count/duration;
    };
    switch (enemy.State()) {
    case EnemyState::Windup: return {start+16+portion(age,span,mage ? 5u : 4u),0,false};
    case EnemyState::Strike: return {start+20+portion(age,span,2),0,false};
    case EnemyState::Recover:
        return mage ? Pose{start+21+portion(age,span,3),0,false}
                    : Pose{start+22+portion(age,span,2),0,false};
    case EnemyState::Hit: return {start+24+portion(age,span,8),0,false};
    case EnemyState::Dead: {
        const unsigned time=settled ? 72 : (std::min)(age,72u)+
            static_cast<unsigned>(std::clamp(terminalSeconds,0.f,1.f)*120.f);
        return {start+32+portion(time,72,mage ? 8u : 10u),0,true};
    }
    case EnemyState::Chase:
        if (enemy.Moving()) return {start+8+(age/8)%8,0,false};
        break;
    case EnemyState::Idle: break;
    }
    return {start+(worldTicks/12)%8,0,false};
}
}
