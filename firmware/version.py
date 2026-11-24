# Writes core/version.gen.h only when it changes, so builds do not recompile everything.
Import("env")
import os, subprocess
root = env.subst("$PROJECT_DIR")
v = subprocess.run(["git", "describe", "--always", "--dirty"], cwd=root, capture_output=True, text=True).stdout.strip() or "unknown"
path = os.path.join(root, "core", "version.gen.h")
text = '#pragma once\n#define FW_VERSION "%s"\n' % v
if not os.path.exists(path) or open(path).read() != text:
    open(path, "w").write(text)
