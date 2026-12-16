"""Run once from the FileCrawler folder:  python patch_crawler.py
Makes every project_crawler.py below this folder write <folder>_MAP.md,
or write to the path given as a second argument."""
import pathlib

OLD = '"out": os.path.join(root, OUTPUT_NAME),'
NEW = '"out": argv[2] if len(argv) > 2 else os.path.join(root, OUTPUT_NAME),'

for path in pathlib.Path(".").rglob("project_crawler.py"):
    data = path.read_bytes()
    if NEW.encode() in data:
        print("already patched:", path)
        continue
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    lines = data.split(nl)
    hits = [i for i, line in enumerate(lines) if OLD.encode() in line]
    if len(hits) != 1 or not lines[hits[0]].lstrip().startswith(b"return"):
        print("NOT patched (unexpected content):", path)
        continue
    i = hits[0]
    pad = lines[i][: len(lines[i]) - len(lines[i].lstrip())]
    lines[i] = lines[i].replace(OLD.encode(), NEW.encode())
    lines[i:i] = [pad + b"global OUTPUT_NAME",
                  pad + b'OUTPUT_NAME = (os.path.basename(root.rstrip(os.sep)) or "project") + "_MAP.md"']
    path.write_bytes(nl.join(lines))
    print("patched:", path)
