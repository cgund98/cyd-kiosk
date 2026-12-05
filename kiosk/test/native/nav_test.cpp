#include "harness.h"
#include "ui/nav.h"

using ui::Level;
using ui::Nav;

TEST(nav_starts_on_the_grid) {
  Nav nav;
  EXPECT_EQ(nav.level(), Level::grid);
  EXPECT_STREQ(nav.utility(), "");
}

TEST(nav_opens_one_utility_and_returns_to_the_grid) {
  Nav nav;
  nav.open("weather");
  EXPECT_EQ(nav.level(), Level::utility);
  EXPECT_STREQ(nav.utility(), "weather");
  nav.back();
  EXPECT_EQ(nav.level(), Level::grid);
  EXPECT_STREQ(nav.utility(), "");
}

TEST(nav_ignores_an_empty_name) {
  Nav nav;
  nav.open("");
  EXPECT_EQ(nav.level(), Level::grid);
  nav.open(nullptr);
  EXPECT_EQ(nav.level(), Level::grid);
}

TEST(nav_back_twice_is_still_the_grid) {
  Nav nav;
  nav.open("weather");
  nav.back();
  nav.back();
  EXPECT_EQ(nav.level(), Level::grid);
}

TEST(nav_a_config_repeat_keeps_the_open_utility) {
  Nav nav;
  nav.open("weather");
  const char* names[] = {"weather", "homeassistant"};
  EXPECT_TRUE(!nav.configChanged(names, 2));
  EXPECT_EQ(nav.level(), Level::utility);
  EXPECT_STREQ(nav.utility(), "weather");
}

TEST(nav_config_that_drops_the_open_utility_returns_to_the_grid) {
  Nav nav;
  nav.open("weather");
  const char* names[] = {"homeassistant"};
  EXPECT_TRUE(nav.configChanged(names, 1));
  EXPECT_EQ(nav.level(), Level::grid);
  EXPECT_STREQ(nav.utility(), "");
}

TEST(nav_config_that_empties_returns_to_the_grid) {
  Nav nav;
  nav.open("weather");
  EXPECT_TRUE(nav.configChanged(nullptr, 0));
  EXPECT_EQ(nav.level(), Level::grid);
}
