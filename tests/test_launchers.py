"""Offline checks of the launchers and their shared server settings."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class LauncherTests(unittest.TestCase):
    def test_dedicated_shortcut_runs_its_neighbor_on_default_windows(self):
        shortcut = ROOT / "eng/Start Dedicated Server.cmd"
        lines = shortcut.read_text(encoding="ascii").splitlines()
        start, = (i for i, line in enumerate(lines) if "powershell.exe" in line)
        # Resolve relative to the shortcut, including when the ZIP path contains spaces.
        self.assertTrue(shortcut.with_name("Dedicated.ps1").is_file())
        self.assertIn(' -NoProfile -ExecutionPolicy Bypass -File "%~dp0Dedicated.ps1" -Action Menu',
                      lines[start])
        # With the module path of PowerShell 7, Windows PowerShell 5.1 finds no Get-FileHash.
        self.assertIn('set "PSModulePath="', lines[:start])

    def test_campaign_chapters(self):
        catalog = (ROOT / "server/campaigns.txt").read_text(encoding="ascii").splitlines()
        self.assertEqual(len(catalog), 14)
        chapters = []
        for campaign, line in enumerate(catalog, 1):
            title, levels = line.split("|")
            self.assertTrue(title)
            for chapter, level in enumerate(levels.split(), 1):
                self.assertRegex(level, rf"^c{campaign}m{chapter}_[a-z_]+$")
                chapters.append(level)
            self.assertIn('"' + chapters[-1] + '"', (ROOT / "src/plugin/finale.hpp").read_text())
        self.assertEqual(len(set(chapters)), 57)

    def test_shared_profile_only_contains_host_settings(self):
        # No credentials, transport overrides, client preferences or per-map
        # difficulty resets in the file shared with the Windows launchers.
        lines = (ROOT / "server/campaign6.cfg").read_text(encoding="ascii").splitlines()
        settings = {}
        for line in lines:
            if not line or line.startswith("//"):
                continue
            key, value = line.split(" ")
            self.assertNotIn(key, settings)
            settings[key] = value
        self.assertEqual(settings, {
            "sv_gametypes": "coop", "sv_allow_lobby_connect_only": "0",
            "sv_cheats": "0", "sv_consistency": "1", "motd_enabled": "0", "sv_alltalk": "1",
            "sv_minrate": "20000", "sv_maxrate": "0", "sv_mincmdrate": "30",
            "net_splitpacket_maxrate": "30000",
        })


if __name__ == "__main__":
    unittest.main()
