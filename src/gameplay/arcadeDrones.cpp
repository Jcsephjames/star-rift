#include "arcadeDrones.hpp"
#include "arcadeSolids.hpp"
#include "repairDrones.hpp"

namespace arcade3d {
namespace {
constexpr Color graphite{24,37,44,255}, bronze{134,80,42,255}, brass{239,169,72,255};
constexpr Color ivory{255,244,211,255}, trim{13,128,91,255}, mint{103,255,195,255};

Matrix placement(Vector2 centre,float angle,float roll,float pitch,float scale) {
    auto m=MatrixMultiply(MatrixScale(scale,scale,scale),MatrixRotateZ(roll));
    m=MatrixMultiply(m,MatrixRotateX(pitch));
    m=MatrixMultiply(m,MatrixRotateY(-angle));
    return MatrixMultiply(m,MatrixTranslate(centre.x,0,centre.y));
}

void cross(const Solid& model,float y,float span,Color paint) {
    model.light({0,y,0},span,.3f,span/3,paint);
    model.light({0,y,0},span/3,.3f,span,paint);
}
} // namespace

void drawRepairDrone(const campaign::drones::Unit& u,float flash) {
    // Keep the Flight Deck drone's ivory dome, recessed optics, medical
    // marking and twin brass jets legible in a 15-pixel silhouette.
    const Solid drone{placement(u.position,u.angle*DEG2RAD,.16f*(u.thrust-1),-.12f-.20f*flash,1)};
    drone.disc({0,0,0},5.1f,4.2f,8,graphite);
    drone.disc({0,2,0},4.8f,1.1f,8,trim);
    drone.disc({0,2.9f,0},4.1f,1.3f,8,ivory);
    drone.plate({0,.3f,-4.7f},5,2,2.1f,.5f,graphite);
    drone.light({0,.7f,-5.7f},3.8f,1.5f,1.4f,flash>0?WHITE:mint);
    cross(drone,3.7f,5.6f,trim);
    for (int side:{-1,1}) {
        const float x=5.65f*side;
        drone.plate({x,0,0},3.9f,3.8f,7,.74f,bronze);
        drone.plate({x,1.4f,-.6f},3.6f,2,5,.68f,brass);
        drone.light({x,0,4.65f},2.55f,1.7f,3+u.thrust,mint);
    }
}

void drawCollectorDrone(Vector2 centre,Vector2 direction,float time,float grip,bool salvageBay,float scale) {
    const float angle=std::atan2(direction.x,-direction.y);
    const Solid drone{placement(centre,angle,.11f*std::sin(time*6),-.14f-.26f*grip,scale)};
    drone.plate({0,0,2},23,4,10,1.6f,graphite);
    drone.disc({0,2,0},8.5f,4,8,graphite);
    drone.disc({0,4.2f,0},7,1.7f,8,{42,140,151,255});
    if (salvageBay) cross(drone,5.3f,10,grip>0?WHITE:mint);
    else drone.disc({0,5.5f,0},3.8f,1.3f,6,grip>0?WHITE:brass);
    for (int side:{-1,1}) {
        // The sliding jaws contract on exactly the same pickup flash clock
        // as the sprite claws. The smaller captured swarm uses these too.
        const float x=side*(10-3*grip);
        drone.plate({x,1,-4},5.6f,4.6f,16,.9f,graphite);
        drone.plate({x,3,-4},4,2.4f,14,.8f,brass);
        drone.plate({x-side*2,2.9f,-11},7,2.6f,3.5f,.72f,brass);
        drone.disc({x,4.7f,1.2f},1.6f,1.2f,6,bronze);
        drone.light({side*6.f,0,9},3,2.1f,5+std::sin(time*38),mint);
    }
}
} // namespace arcade3d
