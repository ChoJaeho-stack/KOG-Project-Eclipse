#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace Character3D {
inline constexpr unsigned MaxJoints = 192, MaxRigNodes = 256;
enum class Motion { Idle, Run, Jump, Fall, Land, Attack1, Attack2, Attack3, SkillK, SkillL, Dodge, Hit, Death, Count };
inline constexpr std::array<const wchar_t*,static_cast<unsigned>(Motion::Count)> MotionNames{
    L"Idle",L"Run",L"Jump",L"Fall",L"Land",L"Attack1",L"Attack2",L"Attack3",L"SkillK",L"SkillL",L"Dodge",L"Hit",L"Death"
};
struct Transform {
    DirectX::XMFLOAT3 translation{0,0,0}, scale{1,1,1};
    DirectX::XMFLOAT4 rotation{0,0,0,1};
};
enum class Channel { Translation, Rotation, Scale };
enum class Interpolation { Linear, Step };
struct RigNode { int parent; Transform bind; std::wstring name; };
struct Joint { unsigned node; DirectX::XMFLOAT4X4 inverseBind; };
struct Track {
    unsigned node;
    Channel channel;
    Interpolation interpolation;
    std::vector<float> time;
    std::vector<DirectX::XMFLOAT4> values;
};
struct Clip { std::wstring name; float duration=0; std::vector<Track> tracks; };
struct Rig {
    std::vector<RigNode> nodes;
    std::vector<Joint> joints;
    std::array<Clip,static_cast<unsigned>(Motion::Count)> clips;
    bool Animated() const noexcept { return !joints.empty(); }
    int JointByName(std::wstring_view name) const noexcept {
        for (unsigned i=0;i<joints.size();++i)
            if (nodes[joints[i].node].name == name) return static_cast<int>(i);
        return -1;
    }
};
struct MotionFrame {
    Motion motion=Motion::Idle;
    // Seconds for ordinary clips, unit progress for combat/landing.
    float time=0;
    double clock=0;
    bool normalized=false;
    unsigned timeline=0;
};
using LocalPose = std::array<Transform,MaxRigNodes>;
using Palette = std::array<DirectX::XMFLOAT4X4,MaxJoints>;

inline bool Loops(Motion motion) noexcept { return motion==Motion::Idle || motion==Motion::Run; }

inline DirectX::XMVECTOR Interpolate(DirectX::FXMVECTOR a, DirectX::FXMVECTOR b, float weight, bool rotation) noexcept
{
    using namespace DirectX;
    if (!rotation) return XMVectorLerp(a,b,weight);
    const auto adjusted = XMVectorGetX(XMVector4Dot(a,b)) < 0 ? XMVectorNegate(b) : b;
    return XMQuaternionNormalize(XMQuaternionSlerp(a,adjusted,weight));
}

inline DirectX::XMMATRIX TransformMatrix(const Transform& t) noexcept
{
    using namespace DirectX;
    return XMMatrixScalingFromVector(XMLoadFloat3(&t.scale)) *
        XMMatrixRotationQuaternion(XMLoadFloat4(&t.rotation)) *
        XMMatrixTranslationFromVector(XMLoadFloat3(&t.translation));
}

inline void Sample(const Rig& rig, MotionFrame frame, LocalPose& pose) noexcept
{
    using namespace DirectX;
    for (unsigned i=0;i<rig.nodes.size();++i) pose[i]=rig.nodes[i].bind;
    const auto* clip=&rig.clips[static_cast<unsigned>(frame.motion)];
    if (clip->tracks.empty()) {
        clip=&rig.clips[0];
        frame.motion=Motion::Idle;
        frame.normalized=false;
    }
    if (clip->duration<=0) return;
    float t=(std::max)(0.0f,frame.time);
    t=frame.normalized ? (std::min)(t,1.0f)*clip->duration :
        Loops(frame.motion) ? std::fmod(t,clip->duration) : (std::min)(t,clip->duration);
    for (const auto& track : clip->tracks) {
        const auto upper=std::upper_bound(track.time.begin(),track.time.end(),t);
        const size_t a=upper==track.time.begin()?0:static_cast<size_t>(upper-track.time.begin()-1);
        const size_t b=(std::min)(a+1,track.time.size()-1);
        const float weight=a==b || track.interpolation==Interpolation::Step ? 0.0f :
            std::clamp((t-track.time[a])/(track.time[b]-track.time[a]),0.0f,1.0f);
        const auto value=Interpolate(XMLoadFloat4(&track.values[a]),XMLoadFloat4(&track.values[b]),
            weight,track.channel==Channel::Rotation);
        auto& node=pose[track.node];
        switch(track.channel) {
        case Channel::Translation: XMStoreFloat3(&node.translation,value); break;
        case Channel::Scale: XMStoreFloat3(&node.scale,value); break;
        case Channel::Rotation: XMStoreFloat4(&node.rotation,value); break;
        }
    }
}

// Keeps the last displayed local pose so an interrupted crossfade is continuous.
class Animator {
public:
    bool Update(const Rig& rig, MotionFrame frame, Palette& palette) noexcept
    {
        using namespace DirectX;
        if (valid_ && frame.motion==last_.motion && frame.time==last_.time &&
            frame.normalized==last_.normalized && frame.timeline==last_.timeline &&
            (frame.clock==last_.clock || (!blending_ && frame.clock>last_.clock))) {
            last_.clock=frame.clock;
            return false;
        }
        const bool reset=!valid_ || frame.clock<last_.clock || frame.timeline!=last_.timeline;
        if (reset) blending_=false;
        else if (frame.motion!=last_.motion) {
            previous_=current_;
            start_=frame.clock;
            blending_=true;
        }
        Sample(rig,frame,current_);
        const float duration=frame.motion==Motion::Hit || frame.motion==Motion::Death ? .035f :
            frame.motion>=Motion::Attack1 && frame.motion<=Motion::SkillL ? .045f : .095f;
        const float weight=std::clamp(static_cast<float>(frame.clock-start_)/duration,0.0f,1.0f);
        if (blending_) {
            for (unsigned i=0;i<rig.nodes.size();++i) {
                auto& dst=current_[i];
                const auto& src=previous_[i];
                XMStoreFloat3(&dst.translation, XMVectorLerp(XMLoadFloat3(&src.translation),XMLoadFloat3(&dst.translation),weight));
                XMStoreFloat3(&dst.scale, XMVectorLerp(XMLoadFloat3(&src.scale),XMLoadFloat3(&dst.scale),weight));
                XMStoreFloat4(&dst.rotation, Interpolate(XMLoadFloat4(&src.rotation),XMLoadFloat4(&dst.rotation),weight,true));
            }
            blending_=weight<1;
        }
        std::array<XMMATRIX,MaxRigNodes> world;
        for (unsigned i=0;i<rig.nodes.size();++i) {
            const auto local=TransformMatrix(current_[i]);
            const auto parent=rig.nodes[i].parent;
            world[i]=parent<0 ? local : local*world[static_cast<unsigned>(parent)];
        }
        for (unsigned i=0;i<rig.joints.size();++i) {
            const auto& j=rig.joints[i];
            XMStoreFloat4x4(&palette[i],XMLoadFloat4x4(&j.inverseBind)*world[j.node]);
        }
        valid_=true;
        last_=frame;
        return true;
    }
private:
    LocalPose previous_{},current_{};
    MotionFrame last_{};
    double start_=0;
    bool valid_=false,blending_=false;
};
}

