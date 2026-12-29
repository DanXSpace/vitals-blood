"""Build an isolated Blood UI driver. Never dispatch real desktop actions."""
from pathlib import Path
import shutil
import subprocess

def build(root, d):
    for source in (root / "src").glob("*.blood"):
        shutil.copy(source, d)
    shutil.copy(root / "tests/fixture.blood", d)
    p = d / "main.blood"
    p.write_text(p.read_text().split("fn session(")[0])
    p = d / "interaction.blood"
    p.write_text(p.read_text().replace("perform(ctx.tasks", "fake_action(ctx.tasks")
                 .replace("typing(ctx,0)", "()").replace("typing(ctx,1)", "()"))
    p = d / "sampler.blood"
    s = p.read_text()
    p.write_text(s[:s.index("fn recent(")] + "fn recent(ctx:Live,k:u64,seconds:u64)->u64{seconds%101}\n" + s[s.index("fn worker("):])
    subprocess.run(["blood","build","--release","--opt","z","-o","probe"],cwd=d,check=True)
