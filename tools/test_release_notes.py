"""Tests for tools/release_notes.py. Run: python -m unittest discover -s tools -p "test_*.py" """
import unittest

from release_notes import group

GENERATED = """## What's Changed
* feat: let bots follow team messages by @someone in https://github.com/o/r/pull/2
* fix: hand over cards as soon as they are ready by @someone in https://github.com/o/r/pull/8
* perf: reduce hook overhead by @someone in https://github.com/o/r/pull/9
* Update the readme by @someone in https://github.com/o/r/pull/10

## New Contributors
* @someone made their first contribution in https://github.com/o/r/pull/2

**Full Changelog**: https://github.com/o/r/compare/v0.1.0...v0.2.0
"""


class GivenGitHubsGeneratedNotes(unittest.TestCase):
    def setUp(self):
        self.notes = group(GENERATED)

    def test_then_changes_are_grouped_by_type_without_the_prefix(self):
        self.assertIn("### New\n- Let bots follow team messages (#2)\n", self.notes)
        self.assertIn("### Fixes\n- Hand over cards as soon as they are ready (#8)\n", self.notes)
        self.assertIn("### Faster\n- Reduce hook overhead (#9)\n", self.notes)

    def test_then_titles_without_a_type_go_to_other(self):
        self.assertIn("### Other\n- Update the readme (#10)\n", self.notes)

    def test_then_authors_links_and_new_contributors_are_left_out(self):
        for gone in ("@someone", "https://github.com/o/r/pull", "New Contributors", "feat:"):
            self.assertNotIn(gone, self.notes)

    def test_then_the_full_changelog_link_stays_at_the_end(self):
        self.assertTrue(self.notes.rstrip().endswith("https://github.com/o/r/compare/v0.1.0...v0.2.0"))

    def test_then_the_groups_come_in_a_fixed_order(self):
        order = [self.notes.index(h) for h in ("### New", "### Fixes", "### Faster", "### Other")]
        self.assertEqual(order, sorted(order))


class GivenNoPullRequestsSinceTheLastRelease(unittest.TestCase):
    def test_then_only_the_changelog_link_remains(self):
        notes = group("**Full Changelog**: https://github.com/o/r/compare/v0.1.0...v0.1.1\n")
        self.assertEqual(notes.strip(), "**Full Changelog**: https://github.com/o/r/compare/v0.1.0...v0.1.1")


if __name__ == "__main__":
    unittest.main()
