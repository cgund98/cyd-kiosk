#pragma once

namespace ui {

// ScreenSink is how taps leave the screen. The view never sees the transport: it
// calls these and the application decides what to publish or close.
//
// Opening a utility view and going back are not here. They change which view is
// showing, which is the screen's own business, so they stay inside ui/ and never
// reach the hub.
struct ScreenSink {
  void* context;
  void (*intent)(void* context, const char* utility, const char* target, const char* verb);
  void (*closeOverlay)(void* context);
};

}  // namespace ui
