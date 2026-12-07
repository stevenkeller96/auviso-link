"""Prüfsumme der Plug-in-Quellen (Examples2027/auvisoLink). Gleich auf jedem Rechner (Zeilenenden egal).
Die Python-Tools vergleichen sie mit build.json im Release und laden das Plug-in nur bei Änderungen neu."""
import hashlib, os, sys

def plugin_hash(root):
    h = hashlib.sha256()
    for d, dirs, files in os.walk(root):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(d, f)
            rel = os.path.relpath(p, root).replace(os.sep, "/")
            h.update(rel.encode("utf-8") + b"\0")
            with open(p, "rb") as fh:
                h.update(fh.read().replace(b"\r\n", b"\n") + b"\0")
    return h.hexdigest()[:16]

if __name__ == "__main__":
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    print(plugin_hash(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "Examples2027", "auvisoLink")))
