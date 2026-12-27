"""PlatformIO hook: frees the USB port from the bridge around an upload."""
import os
import subprocess

Import("env")  # noqa: F821

DECK = os.path.join(env.subst("$PROJECT_DIR"), "bridge", "deck")  # noqa: F821


def tell(name):
    def action(*args, **kwargs):
        subprocess.run([DECK, name], check=False, stdout=subprocess.DEVNULL)
    return action


env.AddPreAction("upload", tell("pause"))  # noqa: F821
env.AddPostAction("upload", tell("resume"))  # noqa: F821
