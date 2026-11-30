#include "../app/src/main/cpp/features/camera/camera_math.hpp"
#include <cassert>
#include <limits>
#include <iostream>

using namespace solis::camera::math;
bool close(float a,float b){return std::fabs(a-b)<.0001f;}
bool close(Vec3 a,Vec3 b){return close(a.x,b.x)&&close(a.y,b.y)&&close(a.z,b.z);}
int main(){
  const Vec3 bone{3, 1.4f, -2}, offset{.4f, .7f, .3f};
  const float heading = stageHeading(lookRotation({1, 0, 0}));
  assert(close(direction(heading,0),{-1,0,0}));
  assert(close(frontRowPosition(bone,heading), bone + Vec3{6,1.4f,0}));
  constexpr float radius = 2.4f;
  auto front = orbitPose(bone,bone,0,heading,0,0,radius,{});
  assert(close(front.position,bone+Vec3{radius,0,0}));
  auto high = orbitPose(bone,bone,0,heading,0,85,radius,{});
  assert(high.position.y > bone.y);
  auto raised = orbitPose(bone,bone,1,heading,0,85,radius,{});
  assert(close(raised.position-high.position, {0,1,0}));
  auto side = orbitPose(bone,bone,0,heading,90,0,radius,{});
  assert(dot(side.position-bone, cross({0,1,0},direction(heading,0))) > radius-.01f);
  for(float yaw : {-180.f,-90.f,0.f,90.f,180.f}) for(float pitch : {-85.f,0.f,45.f,85.f}) {
    auto pose = orbitPose(bone,bone,0,heading,yaw,pitch,radius,offset);
    auto arm = pose.position-bone;
    assert(close(dot(arm,arm),.4f*.4f+.7f*.7f+(radius+offset.z)*(radius+offset.z)));
    assert(close(rotate(pose.rotation,{0,0,1}),normalized(bone-pose.position)));
    auto trailing = orbitPose(bone,bone-Vec3{.4f,.7f,.1f},0,heading,yaw,pitch,radius,offset);
    auto aim = rotate(trailing.rotation,{0,0,1});
    assert(dot(aim,normalized(bone-trailing.position)) > std::cos(radians(.7f)));
  }
  auto coincident = orbitPose(bone,bone,0,heading,0,0,radius,{0,0,-radius});
  assert(close(rotate(coincident.rotation,{0,0,1}),normalized(bone-coincident.position)));
  // A performer moving toward a close camera must never pass through it and flip the view.
  auto closeUp = orbitPose({}, {0,0,.12f}, 0, 0, 0, 0, .05f, {});
  assert(close(closeUp.position.z, -.0375f) && close(rotate(closeUp.rotation,{0,0,1}), {0,0,1}));
  auto lateral = orbitPose({}, {-.08f,0,0}, 0, 0, 0, 0, radius, {});
  auto lens = rotate(lateral.rotation,{0,0,1});
  assert(close(lateral.position, {-.08f,0,-radius}));
  assert(close(lens, normalized(Vec3{-.02f,0,0} - lateral.position)));
  assert(scaledVerticalFov(60,1)==60);
  float sourceAspect=16.f/9.f, portraitAspect=1080.f/2400.f;
  float portraitFov=scaledVerticalFov(51.f,sourceAspect/portraitAspect);
  assert(close(std::tan(radians(portraitFov)/2)*portraitAspect,std::tan(radians(51.f)/2)*sourceAspect));
  assert(close(direction(0,0),{0,0,1}));
  assert(close(direction(90,0),{1,0,0}));
  assert(close(direction(0,90),{0,-1,0}));
  for(Vec3 forward: {Vec3{0,0,1},Vec3{1,0,0},Vec3{0,1,0},Vec3{0,-1,0},Vec3{.3f,.5f,-.4f}}){
    Quat q=lookRotation(forward);
    assert(finite(q));
    assert(close(rotate(q,{0,0,1}),normalized(forward)));
  }
  // A tilted head's roll must survive only when its up vector is used.
  Vec3 tiltedUp=normalized(Vec3{1,1,0});
  assert(close(rotate(lookRotation({0,0,1},tiltedUp),{0,1,0}),tiltedUp));
  assert(close(rotate(lookRotation({0,0,1}),{0,1,0}),{0,1,0}));
  assert(finite(lookRotation({0,0,0})));
  assert(close(normalized(Vec3{std::numeric_limits<float>::quiet_NaN(),0,0}),{0,0,1}));
  assert(wrap(-1,5)==4&&wrap(5,5)==0&&wrap(4,0)==0);
  const Vec3 speed{1,.4f,-.6f};
  for (int fps : {24,30,60,120,240}) {
    Vec3 center{}, previous{};
    const float dt = 1.f/fps;
    for (int frame=1; frame<=fps; ++frame) {
      const Vec3 sample = speed * (frame*dt);
      center = followPosition(center,previous,sample,dt);
      previous = sample;
    }
    const Vec3 lag = speed * (.12f * (1.f - std::exp(-1.f/.12f)));
    assert(close(center,speed-lag));
    for (int frame=0; frame<fps/2; ++frame) center = followPosition(center,speed,speed,dt);
    assert(close(center,speed-lag*std::exp(-.5f/.12f)));
  }
  assert(close(followPosition({}, {}, {.2f,0,0}, 0), {}));
  assert(close(followPosition({}, {}, {3,0,0}, .016f), {3,0,0})); // Timeline cut.
  assert(close(followPosition({}, {}, {.2f,0,0}, .5f), {.2f,0,0})); // Resume after a stall.
  std::cout<<"camera math: orientation, roll, degenerate inputs, wrapping and smoothing passed\n";
}
