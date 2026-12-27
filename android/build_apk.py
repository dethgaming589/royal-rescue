"""Runs buildozer, but skips preview (rc) Android build tools, which fail to install."""
import os
import re
import subprocess
import sys

from buildozer.scripts.client import main
from buildozer.targets.android import TargetAndroid

_list_all = TargetAndroid._android_list_build_tools_versions


def _list_stable(self):
    return [v for v in _list_all(self) if not v.is_prerelease]


TargetAndroid._android_list_build_tools_versions = _list_stable

# A release build is optimised (a debug one compiles SDL with no optimisation at all, so it runs slowly).
# It has to be signed: like a debug build, use a throwaway key made for this build only.
if "release" in sys.argv:
    key, word = "/tmp/test.keystore", "throwaway"
    subprocess.run(["keytool", "-genkeypair", "-keystore", key, "-alias", "test", "-keyalg", "RSA",
                    "-keysize", "2048", "-validity", "10000", "-storepass", word, "-keypass", word,
                    "-dname", "CN=Deth Media"], check=True)
    os.environ.update(P4A_RELEASE_KEYSTORE=key, P4A_RELEASE_KEYALIAS="test",
                      P4A_RELEASE_KEYSTORE_PASSWD=word, P4A_RELEASE_KEYALIAS_PASSWD=word)

sys.argv[0] = re.sub(r"\.py$", "", sys.argv[0])
sys.exit(main())
