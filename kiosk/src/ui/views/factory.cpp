#include "ui/views/content.h"

#include "ui/views/basic_view.h"
#include "ui/views/homeassistant_view.h"
#include "ui/views/weather_view.h"

namespace ui {
namespace views {

Content* make(domain::ValueKind kind, const char* utility, const ScreenSink& sink) {
  switch (kind) {
    case domain::ValueKind::weather:
      return new WeatherView();
    case domain::ValueKind::homeassistant:
      return new HomeAssistantView(utility, sink);
    case domain::ValueKind::none:
    default:
      return new BasicView();
  }
}

}  // namespace views
}  // namespace ui
