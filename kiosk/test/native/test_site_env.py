"""Host tests for the .env reader that feeds the firmware build.

Run with `make kiosk-test`. It needs no toolchain: the module under test is plain
Python precisely so a credential with awkward characters can be checked here rather
than discovered on a panel.
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))

import site_env  # noqa: E402


class ParseTest(unittest.TestCase):
    def test_simple_pairs(self):
        values = site_env.parse("KIOSK_ID=hall\nBROKER_HOST=10.0.0.5\n")
        self.assertEqual(values["KIOSK_ID"], "hall")
        self.assertEqual(values["BROKER_HOST"], "10.0.0.5")

    def test_comments_and_blanks_are_skipped(self):
        values = site_env.parse("# a comment\n\nKIOSK_ID=hall\n")
        self.assertEqual(values, {"KIOSK_ID": "hall"})

    def test_quotes_are_removed_and_content_kept(self):
        values = site_env.parse('WIFI_PASSWORD="a b  c"\n')
        self.assertEqual(values["WIFI_PASSWORD"], "a b  c")

    def test_trailing_comment_goes_from_an_unquoted_value(self):
        values = site_env.parse("BROKER_PORT=1883  # the usual port\n")
        self.assertEqual(values["BROKER_PORT"], "1883")

    def test_a_quoted_value_keeps_its_comment_characters(self):
        values = site_env.parse('WIFI_PASSWORD="pa#ss;word"\n')
        self.assertEqual(values["WIFI_PASSWORD"], "pa#ss;word")

    def test_export_prefix_is_accepted(self):
        values = site_env.parse("export KIOSK_ID=hall\n")
        self.assertEqual(values["KIOSK_ID"], "hall")

    def test_an_empty_value_is_kept(self):
        values = site_env.parse("WIFI_SSID=\n")
        self.assertEqual(values["WIFI_SSID"], "")


class BuildFlagsTest(unittest.TestCase):
    def test_env_wins_over_site(self):
        flags, chosen = site_env.build_flags(
            {"KIOSK_ID": "hall"}, {"kiosk_id": "kitchen"}
        )
        self.assertEqual(chosen["KIOSK_ID"], "hall")
        self.assertIn('-DKIOSK_DEFAULT_ID=\\"hall\\"', flags)

    def test_site_is_the_fallback(self):
        _, chosen = site_env.build_flags({}, {"kiosk_id": "kitchen"})
        self.assertEqual(chosen["KIOSK_ID"], "kitchen")

    def test_the_last_resort_is_the_default(self):
        _, chosen = site_env.build_flags({}, {})
        self.assertEqual(chosen["KIOSK_ID"], "kitchen")
        self.assertEqual(chosen["BROKER_PORT"], "1883")

    def test_an_empty_env_value_falls_through(self):
        _, chosen = site_env.build_flags({"KIOSK_ID": ""}, {"kiosk_id": "kitchen"})
        self.assertEqual(chosen["KIOSK_ID"], "kitchen")

    def test_strings_are_escaped_quotes_and_numbers_are_not(self):
        flags, _ = site_env.build_flags({}, {"broker_port": "1883"})
        self.assertIn("-DKIOSK_DEFAULT_BROKER_PORT=1883", flags)
        for flag in flags:
            if "BROKER_PORT" in flag:
                self.assertNotIn('\\"', flag)

    def test_the_password_problem_characters_survive(self):
        password = 'pa#ss;word$HOME%PATH'
        flags, chosen = site_env.build_flags({}, {"wifi_password": password})
        self.assertEqual(chosen["WIFI_PASSWORD"], password)
        self.assertIn(f'-DKIOSK_WIFI_PASSWORD=\\"{password}\\"', flags)

    def test_quotes_and_backslashes_in_a_value_are_escaped(self):
        flags, _ = site_env.build_flags({}, {"wifi_password": 'a"b\\c'})
        self.assertIn('-DKIOSK_WIFI_PASSWORD=\\"a\\"b\\\\c\\"', flags)

    def test_a_newline_is_refused(self):
        with self.assertRaises(ValueError):
            site_env.build_flags({}, {"wifi_password": "a\nb"})

    def test_a_non_numeric_port_is_refused(self):
        with self.assertRaises(ValueError):
            site_env.build_flags({}, {"broker_port": "eight"})

    def test_the_receipt_flag_is_always_first(self):
        # nvs.cpp keys off this to warn when the build script never ran.
        flags, _ = site_env.build_flags({}, {})
        self.assertEqual(flags[0], "-DKIOSK_SITE_CONFIGURED=1")

    def test_units_default_to_imperial(self):
        flags, chosen = site_env.build_flags({}, {})
        self.assertEqual(chosen["TEMPERATURE_UNITS"], "imperial")
        self.assertIn("-DKIOSK_TEMPERATURE_UNITS_METRIC=0", flags)

    def test_metric_turns_the_flag_on(self):
        flags, chosen = site_env.build_flags({}, {"temperature_units": "metric"})
        self.assertEqual(chosen["TEMPERATURE_UNITS"], "metric")
        self.assertIn("-DKIOSK_TEMPERATURE_UNITS_METRIC=1", flags)

    def test_env_units_win_over_site(self):
        flags, _ = site_env.build_flags(
            {"TEMPERATURE_UNITS": "metric"}, {"temperature_units": "imperial"}
        )
        self.assertIn("-DKIOSK_TEMPERATURE_UNITS_METRIC=1", flags)

    def test_units_are_case_insensitive(self):
        flags, chosen = site_env.build_flags({"TEMPERATURE_UNITS": "Metric"}, {})
        self.assertEqual(chosen["TEMPERATURE_UNITS"], "Metric")
        self.assertIn("-DKIOSK_TEMPERATURE_UNITS_METRIC=1", flags)

    def test_an_unknown_unit_is_refused(self):
        # A silent fallback here would print the wrong scale on the panel, which is
        # exactly the mistake nobody notices.
        with self.assertRaises(ValueError):
            site_env.build_flags({}, {"temperature_units": "kelvin"})

    def test_the_summary_names_the_units(self):
        _, chosen = site_env.build_flags({"TEMPERATURE_UNITS": "metric"}, {})
        self.assertIn("units=metric", site_env.summarise(chosen))

    def test_the_summary_hides_the_password(self):
        _, chosen = site_env.build_flags(
            {}, {"wifi_ssid": "MyNet", "wifi_password": "secret"}
        )
        line = site_env.summarise(chosen)
        self.assertIn("MyNet", line)
        self.assertNotIn("secret", line)


if __name__ == "__main__":
    unittest.main(verbosity=2)
