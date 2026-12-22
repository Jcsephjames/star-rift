#include "laser.hpp"
#include "flightQuad.hpp"
#include "playfield.hpp"
#include "textures.hpp"

bool Laser::IsOffScreen() const {
    return !flight::arena.visible(position,size.x+size.y*.5f);
}

void Laser::Draw(flight::View view,Color weapon) const {
    if (!view.visible(position,size.x+size.y*.5f+flight::maxHitShake)) return;
    const Texture2D bolt = fromEnemy ? enemyBoltTexture : playerBoltTexture;
    const Vector2 right = {direction.y*size.x,-direction.x*size.x};
    const Vector2 down = Vector2Scale(direction,size.y*.5f);
    // The stock sprite already contains coloured pixels. A neutral emissive
    // strip keeps the actual chosen hue, with a light core for dark paints.
    const bool custom=weapon.a && !fromEnemy && !fromInterceptor;
    rlSetTexture(!custom && bolt.id ? bolt.id : rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlNormal3f(0,0,1);
    const float alpha=FadeOpacity();
    if (custom) {
        flight::quad(position,right,down,Fade(weapon,.4f*alpha));
        flight::quad(position,right*.75f,down*.93f,Fade(weapon,alpha));
        flight::quad(position,right*.32f,down*.81f,Fade(ColorLerp(weapon,WHITE,.8f),alpha));
    } else flight::quad(position,right,down,Fade(bolt.id ? WHITE : color,alpha));
    rlEnd();
    rlSetTexture(0);
}
