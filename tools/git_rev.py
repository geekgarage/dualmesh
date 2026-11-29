# SPDX-License-Identifier: MIT
# Prints a build flag with the short git hash for src/version.h (DM_GIT_REV), e.g.
#   -D DM_GIT_REV=\"a1b2c3d\"      (or "a1b2c3d+" when there are uncommitted changes)
# Used from platformio.ini: build_flags = !python tools/git_rev.py
import subprocess

try:
    rev = subprocess.check_output(['git', 'rev-parse', '--short', 'HEAD'], stderr=subprocess.DEVNULL).decode().strip()
    dirty = subprocess.call(['git', 'diff', '--quiet', 'HEAD', '--', 'src', 'lib', 'include'],
                            stderr=subprocess.DEVNULL) != 0
    if dirty:
        rev += '+'
except Exception:
    rev = 'unknown'
print('-D DM_GIT_REV=\\"%s\\"' % rev)
