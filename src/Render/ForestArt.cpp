#include "ForestArt.h"

#include <algorithm>

ForestScene ComposeForest(const Stage& stage, const StageArt& art, const ForestImages& images, ForestQuality quality)
{
    ForestScene scene;
    if (stage.Layout().id != StageId::Forest) return scene;
    const auto aspect = [&](ForestPart part) {
        const auto& image = images[static_cast<std::size_t>(part)];
        return static_cast<float>(image.width) / image.height;
    };
    const auto add = [&](ForestBatch& batch, ForestQuad quad) {
        if (quad.opacity <= 0 || !art.Visible(quad.left + quad.width * 0.5f, quad.top - quad.height * 0.5f,
            quad.width * 0.5f, quad.height * 0.5f)) return;
        if (batch.count < batch.quads.size()) batch.quads[batch.count++] = quad;
        else ++batch.overflow;
    };
    const auto& ground = stage.Layout().surfaces.front();
    const float middle = (ground.left + ground.right) * 0.5f;
    const float time = stage.ElapsedTicks() * static_cast<float>(Stage::Step);
    const auto vista = [&](ForestPart part, float rate, float minHeight, float lift, float opacity) {
        const float displacement = (art.cameraX - middle) * rate;
        const float viewportWidth = art.halfWidth * 2;
        const float width = (std::max)(minHeight * aspect(part),
            viewportWidth + (ground.right - ground.left) * rate + 2.0f);
        const float height = width / aspect(part);
        const float center = art.cameraX - displacement;
        const float driftY = (art.cameraY - 2.1f) * (1 - rate * 0.65f);
        add(scene.world, {part, center - width * 0.5f, driftY + height * 0.5f + lift, width, height, opacity});
    };
    vista(ForestPart::Far, .09f, art.span + 3, 1.55f, 1);
    vista(ForestPart::Mid, .25f, art.span + 1, 1.15f, .88f);
    const float nearHeight = (std::max)(7.0f, art.span * .92f);
    const float nearWidth = nearHeight * aspect(ForestPart::Near);
    const float nearCenter = art.cameraX - (art.cameraX - middle) * .57f;
    add(scene.world, {ForestPart::Near, nearCenter - nearWidth * .83f, nearHeight - .30f, nearWidth, nearHeight, .91f});
    add(scene.world, {ForestPart::Near, nearCenter - nearWidth * .83f + 24.0f, nearHeight - .56f,
        nearWidth, nearHeight, .86f, 1, 0});
    if (quality == ForestQuality::Full) {
        const float lightHeight = art.span + 2;
        const float lightWidth = lightHeight * aspect(ForestPart::Light);
        add(scene.world, {ForestPart::Light, art.cameraX - lightWidth * .52f -
            (art.cameraX - middle) * .08f + std::sin(time * .33f) * .6f,
            art.cameraY + lightHeight * .53f + std::sin(time * .24f) * .4f,
            lightWidth, lightHeight, .32f + std::sin(time * .47f) * .06f});
        for (int i = 0; i < 9; ++i) {
            const float drift = std::fmod(time * (.22f + i * .014f) + i * 6.8f, 60.0f);
            const float x = ground.left + drift;
            const float y = .6f + (i * 11 % 19) * .27f + std::sin(time * .71f + i) * .27f;
            const float size = .08f + (i % 3) * .026f;
            add(scene.world, {ForestPart::Mote, x, y, size, size, .48f + std::sin(time * 1.35f + i) * .24f});
        }
    }
    constexpr float groundHeight = 2.58f;
    const float tileWidth = groundHeight * aspect(ForestPart::Ground);
    for (int tile = 0; ground.left + tile * tileWidth < ground.right; ++tile) {
        const float left = ground.left + tile * tileWidth;
        const float w = (std::min)(tileWidth, ground.right - left);
        const bool mirror = (tile & 1) != 0;
        add(scene.world, {ForestPart::Ground, left, ground.top, w, groundHeight, 1,
            mirror ? 1.0f : 0.0f, mirror ? 1 - w / tileWidth : w / tileWidth});
    }
    for (std::size_t i = 1; i < stage.Layout().surfaces.size(); ++i) {
        const auto& surface = stage.Layout().surfaces[i];
        const float w = surface.right - surface.left;
        const auto part = w >= 5 ? ForestPart::PlatformLong
            : i % 2 ? ForestPart::PlatformMedium : ForestPart::PlatformShort;
        const float h = w / aspect(part);
        add(scene.world, {part, surface.left, surface.top, w, h});
        if (quality == ForestQuality::Full) {
            constexpr float vineHeight = .68f;
            add(scene.world, {ForestPart::Vines, surface.right - w * .28f, surface.top - h * .63f,
                vineHeight * aspect(ForestPart::Vines), vineHeight, .72f});
        }
    }
    for (int i = 0; i < 10; ++i) {
        const float x = ground.left + 1.6f + i * 6.1f;
        const bool plant = i % 3 != 0;
        const auto part = plant ? ForestPart::Plants : ForestPart::Rock;
        const float h = plant ? .48f : .31f;
        add(scene.world, {part, x, h * .85f, h * aspect(part), h, .91f, i % 2 ? 1.0f : 0.0f, i % 2 ? 0.0f : 1.0f});
    }
    const auto& player = stage.GetPlayer();
    float support = ground.top;
    for (const auto& surface : stage.Layout().surfaces) {
        if (player.X() >= surface.left && player.X() <= surface.right && player.Y() + .015f >= surface.top) {
            support = (std::max)(support, surface.top);
        }
    }
    const float height = (std::max)(0.0f, player.Y() - support);
    const float spread = .86f + (std::min)(height, 2.0f) * .32f;
    add(scene.world, {ForestPart::Shadow, player.X() - spread / 2, support + .06f,
        spread, .18f, .62f * (std::max)(0.0f, 1 - height / 2.8f)});
    const float foregroundHeight = 1.48f, foregroundWidth = foregroundHeight * aspect(ForestPart::Foreground);
    for (float anchor : {-13.0f, 4.0f, 21.0f, 39.0f}) {
        const float x = anchor - foregroundWidth / 2 - (art.cameraX - middle) * .18f;
        add(scene.foreground, {ForestPart::Foreground, x, .22f, foregroundWidth, foregroundHeight,
            quality == ForestQuality::Full ? .67f : .49f});
    }
    return scene;
}

ForestScene ComposeLandscape(const Stage& stage, const StageArt& art, const ForestImages& images,
    ForestQuality quality, bool spriteShadow)
{
    if (stage.Layout().id == StageId::Forest) return ComposeForest(stage,art,images,quality);
    ForestScene scene;
    const bool castle = stage.Layout().id == StageId::Citadel;
    const auto& ground = stage.Layout().surfaces.front();
    const float center = (ground.left + ground.right) * .5f;
    const float distance = art.cameraX-center;
    const float time = static_cast<float>(stage.ElapsedTicks()*Stage::Step);
    const auto aspect = [&](ForestPart part) {
        const auto& image = images[static_cast<std::size_t>(part)];
        return static_cast<float>(image.width)/image.height;
    };
    const auto add = [&](ForestBatch& batch, const ForestQuad& q) {
        if (q.opacity<=0 || !art.Visible(q.left+q.width*.5f,q.top-q.height*.5f,q.width*.5f,q.height*.5f))
            return;
        if (batch.count<batch.quads.size()) batch.quads[batch.count++]=q;
        else ++batch.overflow;
    };
    const auto backdrop = [&](ForestPart part,float parallax,float lift,float pad,float opacity) {
        const float ratio=aspect(part);
        const float width=std::max((art.span+pad)*ratio,
            2*art.halfWidth+2*std::abs(distance)*parallax+2.0f);
        const float height=width/ratio;
        add(scene.world,{part,art.cameraX-distance*parallax-width*.5f,
            art.cameraY+height*.5f+lift,width,height,opacity});
    };
    backdrop(ForestPart::Far,.10f,0,3.2f,1);
    backdrop(ForestPart::Mid,castle ? .31f : .28f,-.80f,1.3f,.93f);
    const float nearHeight=std::max(5.8f,art.span*.72f);
    const float nearWidth=nearHeight*aspect(ForestPart::Near);
    const float nearOrigin=art.cameraX-distance*.54f-nearWidth*.62f;
    for(int tile=-1;tile<=1;++tile) {
        const bool flip=tile!=0;
        add(scene.world,{ForestPart::Near,nearOrigin+tile*nearWidth*.93f,nearHeight-1.05f,
            nearWidth,nearHeight,castle ? .62f : .78f,flip ? 1.f : 0.f,flip ? 0.f : 1.f});
    }
    if(quality==ForestQuality::Full) {
        const float height=art.span+1, width=height*aspect(ForestPart::Light);
        add(scene.world,{ForestPart::Light,art.cameraX-width*.51f-distance*.15f+std::sin(time*.27f)*.43f,
            art.cameraY+height*.54f,width,height,castle ? .38f : .28f});
        for(int i=0;i<12;++i) {
            const float x=ground.left+std::fmod(i*5.73f+time*(.22f+.012f*i), ground.right-ground.left);
            const float y=.43f+float(i*13%28)*.26f+std::sin(time*.68f+i)*.18f;
            const float size=.055f+float(i%3)*.020f;
            add(scene.world,{ForestPart::Mote,x,y,size,size,.31f+std::sin(time*1.14f+i)*.14f});
        }
    }
    constexpr float groundHeight=2.45f;
    const float tileWidth=groundHeight*aspect(ForestPart::Ground);
    for(int i=0;ground.left+i*tileWidth<ground.right;++i) {
        const float left=ground.left+i*tileWidth;
        const float width=std::min(tileWidth,ground.right-left);
        const bool flip=(i&1)!=0;
        const float underTop=ground.top-groundHeight*.64f;
        const float underHeight=tileWidth/aspect(ForestPart::Rock);
        const float bottom=art.cameraY-art.span*.5f;
        for (float top=underTop;top>bottom;top-=underHeight) {
            add(scene.world,{ForestPart::Rock,left,top,width,underHeight,1,
                flip ? 1.f : 0.f,flip ? 1-width/tileWidth : width/tileWidth});
        }
        add(scene.world,{ForestPart::Ground,left,ground.top,width,groundHeight,1,
            flip ? 1.f : 0.f,flip ? 1-width/tileWidth : width/tileWidth});
    }
    for(std::size_t i=1;i<stage.Layout().surfaces.size();++i) {
        const auto& p=stage.Layout().surfaces[i];
        const float width=p.right-p.left;
        const auto part=width>4.1f ? ForestPart::PlatformLong :
            i%2 ? ForestPart::PlatformShort : ForestPart::PlatformMedium;
        add(scene.world,{part,p.left,p.top,width,width/aspect(part)});
    }
    if(spriteShadow) {
        const auto& player=stage.GetPlayer();
        float support=ground.top;
        for(const auto& p:stage.Layout().surfaces)
            if(player.X()>=p.left && player.X()<=p.right && player.Y()+.015f>=p.top)
                support=std::max(support,p.top);
        const float gap=std::max(0.f,player.Y()-support);
        const float width=.88f+.16f*std::min(gap,2.0f);
        add(scene.world,{ForestPart::Shadow,player.X()-width*.5f,support+.045f,width,.18f,
            .57f*std::max(0.f,1-gap/2.4f)});
    }
    // Only edge ornaments dip into play space; no foreground canopy crosses head height.
    const float height=castle ? .96f : 1.08f, width=height*aspect(ForestPart::Foreground);
    for(int i=0;i<4;++i) {
        const float x=ground.left+2.2f+float(i)*15.0f-distance*.16f;
        add(scene.foreground,{ForestPart::Foreground,x-width*.5f,.18f,width,height,
            quality==ForestQuality::Full ? .62f : .38f});
    }
    return scene;
}

