#include "runtime/settings.hpp"
#include <cassert>
#include <cmath>
#include <thread>
#include <vector>
int main(){
  using namespace solis;
  const auto m = settings()->motion;
  assert(!m.physicsEnabled && m.damping == .4f && m.stiffness == 0 && m.spring == 1.3f && m.average == .25f);
  assert(m.armCorrection && !m.scaleEnabled && m.boneScale == 1.1f && !m.limitEnabled);
  assert(m.limitX == 1 && m.limitY == 1 && m.limitZ == 1);
  assert(settings()->cameraEnabled==false);
  assert(!settings()->dressingRoomWideOrbit && !settings()->dressingRoomDisableDof);
  assert(applySettings(R"({"dressingRoomWideOrbit":true,"damping":0.25,"spring":1.2,"average":0.2})"));
  assert(settings()->dressingRoomWideOrbit && !settings()->dressingRoomDisableDof);
  assert(settings()->motion.damping == .25f && settings()->motion.spring == 1.2f && settings()->motion.average == .2f);
  assert(applySettings(R"({"dressingRoomDisableDof":true})"));
  assert(!settings()->dressingRoomWideOrbit && settings()->dressingRoomDisableDof && !settings()->cameraEnabled);
  assert(!settings()->cameraProfiles[CameraMode::Follow].smoothFollow);
  assert(settings()->cameraProfiles[CameraMode::FirstPerson].followOffsetX == .06f);
  assert(settings()->cameraProfiles[CameraMode::Follow].followOffsetX == 0 && settings()->cameraProfiles[CameraMode::Follow].orbitElevation == 10);
  assert(applySettings(R"({"cameraProfiles":{"firstPerson":{"followOffsetX":0},"follow":{"orbitElevation":0}}})"));
  assert(settings()->cameraProfiles[CameraMode::FirstPerson].followOffsetX == 0 && settings()->cameraProfiles[CameraMode::Follow].orbitElevation == 0);
  assert(settings()->cameraProfiles[CameraMode::Free].orbitAzimuth == 0 && settings()->cameraProfiles[CameraMode::Free].orbitElevation == 0);
  assert(applySettings(R"({"orbitAzimuth":144,"orbitElevation":-200})"));
  assert(settings()->cameraProfiles[CameraMode::Free].orbitAzimuth == 144 && settings()->cameraProfiles[CameraMode::Free].orbitElevation == -85);
  assert(applySettings(R"({"cameraEnabled":true,"cameraFov":999,"fps":999,"renderScale":-1,"targetIndex":-9})"));
  auto first=settings();assert(first->cameraEnabled&&first->cameraProfiles[CameraMode::Free].cameraFov==120&&first->fps==240&&first->renderScale==.25f&&first->cameraProfiles[CameraMode::Free].targetIndex==0);
  assert(first->cameraProfiles[CameraMode::Free].orbitAzimuth == 0 && first->cameraProfiles[CameraMode::Free].orbitElevation == 0);
  assert(!applySettings("not json"));assert(settings()==first);
  assert(!applySettings(R"({"fps":"bad"})"));assert(settings()==first);
  assert(applySettings(R"({"enabled":false,"cameraFov":45})"));assert(!settings()->enabled&&settings()->cameraProfiles[CameraMode::Free].cameraFov==45);
  assert(first->cameraEnabled&&first->cameraProfiles[CameraMode::Free].cameraFov==120); // Published snapshots remain immutable.
  assert(applySettings(R"({"orientation":1,"cameraProfiles":{"free":{"cameraFov":35},"firstPerson":{"followOffsetX":2}}})"));
  const auto portrait=settings();
  assert(portrait->cameraProfiles[CameraMode::Free].cameraFov==35 && portrait->cameraProfiles[CameraMode::Follow].cameraFov==10);
  assert(portrait->cameraProfiles[CameraMode::Follow].followDistance==2.4f && portrait->cameraProfiles[CameraMode::FirstPerson].cameraFov==80);
  assert(applySettings(R"({"cameraMode":1,"orientation":1,"cameraProfiles":{"follow":{"followDistance":2.8}}})"));
  const auto& explicitDistance = settings()->cameraProfiles[CameraMode::Follow];
  assert(!explicitDistance.automaticDistance && explicitDistance.followDistance == 2.8f);
  assert(applySettings(R"({"cameraProfiles":{"follow":{"targetIndex":20,"smoothFollow":true},"firstPerson":{"targetIndex":6}}})"));
  assert(settings()->cameraProfiles[CameraMode::Follow].smoothFollow);
  assert(settings()->cameraProfiles[CameraMode::Follow].targetIndex == 9);
  assert(settings()->cameraProfiles[CameraMode::FirstPerson].targetIndex == 6);
  assert(portrait->cameraProfiles[CameraMode::Free].followOffsetX==0 && portrait->cameraProfiles[CameraMode::FirstPerson].followOffsetX==2);
  for (auto orientation : {Orientation::Original,Orientation::Landscape}) assert(CameraParameters::defaults(CameraMode::Follow,orientation).followDistance==10.f);
  assert(applySettings(R"({"orientation":2,"cameraProfiles":{"follow":{"followDistance":4.25}}})"));
  assert(settings()->cameraProfiles[CameraMode::Follow].followDistance==4.25f);
  assert(applySettings(R"({"cameraMode":2,"cameraResetGeneration":7})"));
  assert(!settings()->perModeResetCounters && settings()->cameraResetGeneration==7 && settings()->cameraProfileResets[CameraMode::FirstPerson]==0);
  std::vector<std::thread> workers;
  for(int n=0;n<4;n++)workers.emplace_back([n]{for(int i=0;i<200;i++){
    if(n==0)assert(applySettings(i%2?R"({"fps":60,"cameraFov":40})":R"({"fps":120,"cameraFov":80})"));
    auto s=settings();assert(std::isfinite(s->cameraProfiles[CameraMode::Free].cameraFov)&&s->fps>=0&&s->fps<=240);
  }});
  for(auto& worker:workers)worker.join();
}
