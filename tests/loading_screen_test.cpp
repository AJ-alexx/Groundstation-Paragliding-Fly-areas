#include "loading_screen.h"

#include <cassert>
#include <memory>

int main() {
  static_assert(flat::LOADING_SCREEN_LIMIT_MS == 300000);
  flat::LoadingButtonGate gate;
  assert(gate.accept(false, true));
  assert(!gate.accept(true, true));
  assert(!gate.accept(false, true));
  assert(!gate.accept(false, false));
  assert(gate.accept(false, true));
  assert(!gate.accept(true, false));
  assert(gate.accept(false, false));
  flat::LoadingScreen loading;
  assert(!loading.shouldShow(0, false));
  loading.start(1000, true);
  assert(loading.initial() && loading.shouldShow(1000, true) && loading.needsDraw());
  loading.drawn();
  assert(!loading.shouldShow(1001, true));

  loading.start(0xfffffff0u, false);
  assert(!loading.initial() && loading.shouldShow(0xfffffff0u, false));
  loading.drawn();
  assert(loading.shouldShow(0xfffffff0u + flat::LOADING_SCREEN_LIMIT_MS - 1, false));
  assert(!loading.shouldShow(0xfffffff0u + flat::LOADING_SCREEN_LIMIT_MS, false));
  loading.start(100, false);
  loading.cancel();
  assert(!loading.shouldShow(101, false));

  auto frame = std::unique_ptr<flat::Snapshot>(new flat::Snapshot());
  assert(flat::loadingWidgetsReady(*frame));
  frame->config.widgets.slots[0].station = 123;
  assert(!flat::loadingWidgetsReady(*frame));
  uint8_t pixel = 0;
  frame->widgets[0].pixels = &pixel;
  assert(flat::loadingWidgetsReady(*frame));
  frame->widgets[0].loading = true;
  assert(flat::loadingRequestsRunning(*frame));
  frame->widgets[0].loading = false;
  assert(!flat::loadingRequestsRunning(*frame));
  frame->forecast.fetching = true;
  assert(flat::loadingRequestsRunning(*frame));
  frame->forecast.fetching = false;
  frame->dhv.pages[flat::DHV_GENERAL] = 1;
  assert(!flat::loadingDhvReady(*frame));
  flat::DhvClub club;
  frame->dhv.clubs[flat::DHV_GENERAL].data = &club;
  assert(flat::loadingDhvReady(*frame));
  frame->dhv.clubs[flat::DHV_GENERAL].loading = true;
  assert(flat::loadingRequestsRunning(*frame));
}
