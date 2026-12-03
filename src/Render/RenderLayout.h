#pragma once

#include "StageArt.h"

#include <algorithm>
#include <cmath>

// Each array matches one float4 in VSStage's constant buffer.
struct StageInstance {
    std::array<float, 4> axes;
    std::array<float, 4> centerDepth;
    ArtColor tint;
    std::array<float, 4> parameters;
};

inline constexpr float StageNear = 0.1f, StageFar = 50.0f, StageViewZ = 20.0f;

inline StageInstance ProjectBox(const ArtBox& box, float cameraX, float cameraY, float sx, float sy) noexcept
{
    const float sin = box.angle == 0.0f ? 0.0f : std::sin(box.angle);
    const float cos = box.angle == 0.0f ? 1.0f : std::cos(box.angle);
    constexpr float sz = 1.0f / (StageFar - StageNear);
    const float w = box.width * 0.5f, h = box.height * 0.5f;
    ArtColor tint = box.color;
    tint[3] = static_cast<float>(box.shape);
    return {{w * cos * sx, w * sin * sy, -h * sin * sx, h * cos * sy},
        {(box.x - cameraX) * sx, (box.y - cameraY) * sy,
            (box.z + StageViewZ - StageNear) * sz, box.depth * 0.5f * sz}, tint,
        {std::clamp(box.color[3], 0.0f, 1.0f), 0.0f, 0.0f, 0.0f}};
}

struct PanelRect { float x, y, width, height; };

inline constexpr unsigned PanelWidth = 640;
inline constexpr unsigned OverlayHeight = 168;
inline constexpr unsigned InventoryHeight = 406;
inline constexpr unsigned GrowthHeight = 274;
inline constexpr int OverlayMaxLines = 5;

struct TextRow { int top, bottom; };

inline TextRow OverlayRow(int index, int rows) noexcept
{
    const int top = rows <= 2 ? 24 : 8;
    constexpr int headingHeight = 41, lineHeight = 27;
    if (index == 0) return {top, top + headingHeight};
    const int y = top + headingHeight + 3 + (index - 1) * lineHeight;
    return {y, y + lineHeight - 1};
}

inline PanelRect FitPanel(float viewportWidth, float viewportHeight, float imageWidth, float imageHeight,
    float maximumWidth, bool modal) noexcept
{
    constexpr float margin = 8.0f;
    if (viewportWidth <= 2 * margin || viewportHeight <= 2 * margin) return {};
    const float ratio = imageWidth / imageHeight;
    const float width = (std::min)({viewportWidth - 2 * margin, maximumWidth, (viewportHeight - 2 * margin) * ratio});
    const float height = width / ratio;
    return {(viewportWidth - width) * 0.5f, modal ? (viewportHeight - height) * 0.5f : viewportHeight - height - margin,
        width, height};
}
inline constexpr unsigned HudPanelHeight = 128;
inline PanelRect HudRect(float w,float h,int panel) noexcept
{
    if (w<=16 || h<=16) return {};
    const float scale=std::clamp((std::min)(w/960.0f,h/540.0f),.28f,1.55f);
    const float width=(panel==2?384.0f:panel==3?370.0f:310.0f)*scale;
    const float height=width*HudPanelHeight/PanelWidth;
    const float margin=9*scale;
    const float x=panel==0?margin:panel==1?w-width-margin:(w-width)*.5f;
    const float y=panel==2?h-height-margin:panel==3?72*scale:margin;
    return {x,y,width,height};
}
inline int MenuHit(float w,float h,bool cards,int x,int y,bool characters=false) noexcept
{
    const float scale=std::clamp(h/900.0f,1.0f,1.45f);
    const auto panel=FitPanel(w,h,PanelWidth,OverlayHeight,(characters ? 600.0f : PanelWidth)*scale,!characters);
    if (panel.width<=0 || panel.height<=0) return -1;
    const float localX=(x-panel.x)*PanelWidth/panel.width;
    const float localY=(y-panel.y)*OverlayHeight/panel.height;
    if (cards) {
        if (localY<45 || localY>=141 || localX<20 || localX>=612) return -1;
        const int card=static_cast<int>(localX-20)/200;
        return static_cast<int>(localX-20)%200<192 ? card : -1;
    }
    for(int i=0;i<4;++i){
        const auto row=OverlayRow(i+1,5);
        if(localX>=72 && localX<568 && localY>=row.top && localY<row.bottom) return i;
    }
    return -1;
}
