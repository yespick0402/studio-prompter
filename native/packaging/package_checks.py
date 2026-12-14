"""CI-only package/source checks. No Python needed by user."""
import argparse, hashlib, json, os, struct, tarfile, shutil, plistlib
from pathlib import Path, PurePosixPath
QT_VERSION = "6.12.1"
VERSION = "0.5.10"
SOURCE_SHA = "cedb7a6dd4aec5d1c9d03df46028a523c9a274869528a6f3041667f47d14966f"
SOURCE_URL = "https://download.qt.io/official_releases/qt/6.12/6.12.1/single/qt-everywhere-src-6.12.1.tar.xz"
MODULES = {"qtbase","qtdeclarative","qtshadertools","qtsvg","qtimageformats","qttranslations","qttools"}
def digest(path):
    with open(path,"rb") as f: return hashlib.file_digest(f,"sha256").hexdigest()
def notices(archive,out):
    assert digest(archive)==SOURCE_SHA,"Qt source SHA mismatch"
    out.mkdir(parents=True,exist_ok=True)
    n=0
    with tarfile.open(archive,"r|xz") as tf:
        for m in tf:
            p=PurePosixPath(m.name)
            if not m.isfile() or p.is_absolute() or ".." in p.parts or len(p.parts)<2: continue
            parts=p.parts[1:]
            if len(parts)>1 and parts[0] not in MODULES and parts[0]!="LICENSES": continue
            b=p.name.lower()
            if not ("LICENSES" in parts or b.startswith(("license","licence","copying","copyright","notice")) or b=="qt_attribution.json" or b.endswith((".spdx",".spdx.json"))): continue
            if m.size>8*1024*1024: raise RuntimeError(f"oversized notice: {p}")
            dest=out.joinpath(*parts);dest.parent.mkdir(parents=True,exist_ok=True)
            with tf.extractfile(m) as src,dest.open("wb") as dst: shutil.copyfileobj(src,dst)
            n+=1
    names=[p.name.lower() for p in out.rglob("*") if p.is_file()]
    assert any("lgpl-3.0" in x for x in names),"LGPL text missing"
    assert any(x.startswith("gpl-3.0") for x in names),"GPL text missing"
    assert "qt_attribution.json" in names,"Qt attribution metadata missing"
    (out/"SOURCE.json").write_text(json.dumps({"qt":QT_VERSION,"source":SOURCE_URL,"sha256":SOURCE_SHA,"notice_files":n},indent=2)+"\n",encoding="utf-8")
    print(f"QT_SOURCE_SHA256_PASS {SOURCE_SHA} NOTICE_FILES={n}")
def entries(root):
    result=[]
    for p in sorted(root.rglob("*"),key=lambda x:x.relative_to(root).as_posix()):
        rel=p.relative_to(root).as_posix()
        if rel=="MANIFEST.json": continue
        if p.is_symlink():
            target=os.readlink(p)
            assert not os.path.isabs(target) and p.resolve().is_relative_to(root.resolve()),f"escaping symlink {rel}"
            result.append({"path":rel,"link":target})
        elif p.is_file(): result.append({"path":rel,"size":p.stat().st_size,"sha256":digest(p)})
    return result
def manifest(root,platform,sha):
    data={"version":VERSION,"qt":QT_VERSION,"target":platform,"source_commit":sha,"qt_source_sha256":SOURCE_SHA,"files":entries(root)}
    (root/"MANIFEST.json").write_text(json.dumps(data,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print("MANIFEST_CREATED",len(data["files"]))
def verify(root):
    data=json.loads((root/"MANIFEST.json").read_text(encoding="utf-8"))
    assert data["version"]==VERSION and data["qt"]==QT_VERSION
    assert data["files"]==entries(root),"package manifest mismatch"
    assert (root/"QT_NOTICES"/"SOURCE.json").is_file()
    if data["target"]=="windows-x64":
        for f in ["PrompterEngineLab.exe","Qt6Core.dll","Qt6Gui.dll","Qt6Widgets.dll","Qt6Quick.dll","platforms/qwindows.dll"]:
            assert (root/f).is_file(),f"missing {f}"
        for p in root.rglob("*"):
            if p.is_file() and p.suffix.lower() in {".dll",".exe"}:
                with p.open("rb") as f:
                    assert f.read(2)==b"MZ",str(p)
                    f.seek(0x3c);offset=struct.unpack("<I",f.read(4))[0]
                    f.seek(offset);assert f.read(4)==b"PE\0\0",str(p)
                    assert struct.unpack("<H",f.read(2))[0]==0x8664,f"not x64 {p}"
    elif data["target"]=="mac-arm64":
        app=root/"PrompterEngineLab.app"/"Contents"
        for f in ["MacOS/PrompterEngineLab","Info.plist","PlugIns/platforms/libqcocoa.dylib"]:
            assert (app/f).is_file(),f"missing {f}"
        with (app/"Info.plist").open("rb") as f: info=plistlib.load(f)
        assert info["CFBundleIdentifier"]=="com.studioprompter.v2.enginelab"
        assert info["CFBundleShortVersionString"]==VERSION and info["CFBundleVersion"]==VERSION
    else: raise RuntimeError("unknown target")
    print("PACKAGE_MANIFEST_AND_STRUCTURE_PASS",data["target"],len(data["files"]))
p=argparse.ArgumentParser();sp=p.add_subparsers(dest="action",required=True)
s=sp.add_parser("notices");s.add_argument("archive",type=Path);s.add_argument("out",type=Path)
s=sp.add_parser("manifest");s.add_argument("root",type=Path);s.add_argument("platform");s.add_argument("sha")
s=sp.add_parser("verify");s.add_argument("root",type=Path)
a=p.parse_args()
if a.action=="notices": notices(a.archive,a.out)
elif a.action=="manifest": manifest(a.root,a.platform,a.sha)
else: verify(a.root)
