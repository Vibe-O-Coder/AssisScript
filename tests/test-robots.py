"""Exercise the AssisScript robots policy with independent expected decisions."""

import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SUFFIX = ".exe" if os.name == "nt" else ""
COMPILER = Path(os.environ.get("ASSIS_BIN", ROOT / "bin" / f"assis{SUFFIX}")).resolve()


def literal(value):
    return f"utf8({json.dumps(value, ensure_ascii=False)})"


class Robots(unittest.TestCase):
    def exercise(self, cases):
        body = "\n".join(
            f"assert(robots::allowed({literal(policy)}, {literal(agent)}, {literal(path)}) == {answer});"
            for policy, agent, path, answer in cases
        )
        source = f'import "std/robots.assis";\nsafe fn main():int{{\n{body}\nreturn 0;}}'
        with tempfile.TemporaryDirectory(dir=ROOT / "build", prefix="robots-") as work:
            fixture = Path(work) / "rules.assis"
            fixture.write_text(source, encoding="utf-8")
            for flags in ([], ["--no-opt"]):
                result = subprocess.run([COMPILER, "run", fixture, "--safe", "--debug", *flags],
                                        capture_output=True, timeout=60)
                self.assertEqual((result.returncode, result.stdout, result.stderr), (0, b"", b""))

    def test_group_selection_paths_and_invalid_input(self):
        groups = ("\ufeffUser-agent: *\r\nDisallow: /\r\n"
                  "User-Agent: Other\nUser-agent: AssisBot\nSitemap: https://example.test/sitemap.xml\n"
                  "Disallow: /private*\nAllow: /private/notice$ # exact\n"
                  "User-agent: assisbot\nAllow: /private/shared\nDisallow: /private/shared\n")
        cases = [(groups, "AssisBot", path, answer) for path, answer in (
            ("/public", 1), ("/Private", 1), ("/private", 0), ("/private/notice", 1),
            ("/private/notice?extra=1", 0), ("/private/shared", 1), ("/private/other", 0))]
        cases += [(groups, "Crawler", "/public", 0), (groups, "Crawler", "/robots.txt", 1),
                  (groups, "Crawler", "/Robots.txt", 0), (groups, "Crawler", "/r%6fbots.txt", 1),
                  ("Disallow: /\nUser-agent: Other\nDisallow: /", "Crawler", "/public", 1),
                  ("User-agent: *\nDisallow: /\nUser-agent: AssisBot\n", "AssisBot", "/public", 1),
                  ("User-agent: *\nDisallow: /café", "AssisBot", "/caf%C3%a9", 0),
                  ("User-agent: *\nDisallow: /r%2fs", "AssisBot", "/r/s", 1),
                  ("User-agent: *\nDisallow: /r%2fs", "AssisBot", "/r%2Fs", 0),
                  ("User-agent: *\nDisallow: /p%2A%24", "AssisBot", "/p%2a%24", 0),
                  ("User-agent: *\nDisallow: /bad%p0", "AssisBot", "/good", 1),
                  (groups, "Invalid/Agent", "/public", -1), (groups, "AssisBot", "public", -1),
                  (groups, "AssisBot", "/bad#fragment", -1), (groups, "AssisBot", "/bad%g0", -1)]
        self.exercise(cases)

    def test_wildcards_against_regular_expression_oracle(self):
        rng = random.Random(9309)
        cases = []
        for _ in range(120):
            rule = "/" + "".join(rng.choices("aaabbc/*", k=rng.randrange(1, 9)))
            target = "/" + "".join(rng.choices("aabbc/", k=rng.randrange(0, 10)))
            exact = rng.choice((True, False))
            oracle = re.escape(rule).replace(r"\*", ".*") + ("$" if exact else "")
            pattern = rule + ("$" if exact else "")
            cases.append(("User-agent: *\nDisallow: " + pattern, "AssisBot", target,
                          int(re.match(oracle, target) is None)))
        self.exercise(cases)

    def test_rule_and_target_limits_fail_closed(self):
        self.exercise([
            ("User-agent: *\n" + "Disallow: /a$\n" * 1025, "AssisBot", "/b", -4),
            ("", "AssisBot", "/" + "a" * 8191, -4),
        ])


if __name__ == "__main__":
    unittest.main(verbosity=2)
