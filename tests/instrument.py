"""Inject presentation feedback only into a private copy of the application."""
from pathlib import Path
import shutil, sys
target=Path(sys.argv[1])
for source in Path("src").glob("*.blood"):
    shutil.copy(source,target)
shutil.copy("tests/presentation.blood",target)
def patch(name,changes):
    path=target/(name+".blood")
    code=path.read_text()
    for old,new in changes:
        assert old in code,old
        code=code.replace(old,new)
    path.write_text(code)
patch("package", [('"dlsym"','"dlsym","dlopen"')])
patch("wayland", [
    ("extern service Wayland {",'''extern service Wayland {
    fn load(@ptr name:[u8],flags:i32)->u64="dlopen"
    @c_symbol("vitals_feedback")
    fn feedback()->std.ffi.CFn<fn(u64,u64,u32,u64,u64)->i32>'''),
    ("struct Screen {","struct Screen {probe:Probe,"),
    ("    Wayland.set(buffer,buffer)","    mark(mut screen.probe,surface,addr,width,height)\n    Wayland.set(buffer,buffer)")])
patch("main",[
    ("let e=wait_event(mut ctx,screen,ready,delay)","let probe=std.mem.replace(mut screen.probe,Probe{source:0,start:0,feedback:0})\n        let e=next_input(mut probe,mut ctx,screen,ready)\n        screen.probe=move probe"),
    ("let screen=Screen{display","let probe=setup(display)\n    if probe.source==0{return 77}\n    let screen=Screen{probe:move probe,display"),
    ("needs {std.tasks.Tasks,","needs {std.sys.Stdio,std.tasks.Tasks,"),
    ("    0\n}\npub fn main","    report(screen.probe)\n}\npub fn main")])
