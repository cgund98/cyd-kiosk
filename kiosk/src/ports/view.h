#pragma once

#include "domain/model.h"

namespace ports {

// View paints a frame. It reads the model, compares revisions against what it last
// drew, and returns. It never publishes, never parses and never blocks.
class View {
 public:
  virtual ~View() = default;
  virtual void apply(const domain::ViewModel& model) = 0;
};

}  // namespace ports
