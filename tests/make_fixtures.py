#!/usr/bin/env python3
# Gera pacotes de teste inofensivos (zips, 7z, pastas) para os testes do nucleo.
import os, sys, zipfile, shutil, subprocess, stat

FX = os.path.dirname(os.path.abspath(__file__)) + "/fx"
OUT = sys.argv[1]
shutil.rmtree(OUT, ignore_errors=True)
os.makedirs(OUT)
WITHSH = open(FX + "/withsh.asi", "rb").read()   # .asi de verdade que importa ScriptHookRDR2.dll
PLAIN = open(FX + "/plain.asi", "rb").read()     # .asi sem ScriptHook

def z(name, files, dirs=()):
    p = os.path.join(OUT, name)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with zipfile.ZipFile(p, "w", zipfile.ZIP_DEFLATED) as zf:
        for d in dirs:
            zf.writestr(zipfile.ZipInfo(d), b"")
        for n, data in files.items():
            if isinstance(data, str): data = data.encode()
            zf.writestr(n, data)
    return p

# ---- catalogo do launcher (como em D:\#Jogos\Mods RDR2\arquivos)
A = OUT + "/arquivos/"
z("arquivos/1 Base.zip", {"dinput8.dll": b"loader", "ScriptHookRDR2.dll": b"scripthook", "vfs.asi": b"vfs", "ModManager.Core.dll": b"mm", "lml/stream/.keep": b""})
z("arquivos/6 Dynamic Seasons.zip", {"DynamicSeasons.asi": b"ds", "DynamicSeasons.ini": "[a]\nx=1\n", "Seasons/data.bin": b"s"})
z("arquivos/9 RDO Improvements.zip", {"RDOI/lml/Red Dead Online Improvements/install.xml": "<Name>RDO</Name>", "RDOI/lml/Red Dead Online Improvements/stream/a.ytd": b"y" * 3000, "RDOI/RDOImprovements.asi": b"rdoi", "RDOI/leia.txt": "x"})
z("arquivos/21 No Wanted in Blackwater.zip", {"NoWantedInBlackwater.asi": b"nw", "NoWantedInBlackwater.ini": "[General]\nEnabled=1\n"})
z("arquivos/16 Masked.zip", {"Masked.asi": b"mk", "Masked.ini": "a=1\n"})

# ---- pacotes baixados
P = OUT + "/pacotes/"
z("pacotes/ModA-1234-1-0-1700000000.zip", {"ModA/ModA.asi": PLAIN, "ModA/ModA.ini": "[ModA]\nSpeed=1\n", "ModA/ModAData/x.dat": b"data", "ModA/readme.txt": "leia"})
z("pacotes/ModSH.zip", {"ModSH.asi": WITHSH, "ModSH.ini": "v=1\n"})
z("pacotes/Cool Horse.zip", {"Cool Horse v2/install.xml": "<ModInstaller><Name>Cool Horse</Name><Version>2.0</Version></ModInstaller>", "Cool Horse v2/stream/horse.ytd": b"h" * 500, "Cool Horse v2/replace/a.ymt": b"r"})
z("pacotes/Pack.zip", {"Pack/lml/MyLml/install.xml": "<Name>My Lml</Name>", "Pack/lml/MyLml/stream/a.ytd": b"a", "Pack/lml/lml/Other/stream/b.ytd": b"b"})
z("pacotes/Variants.zip", {"Option A/Var.asi": PLAIN, "Option A/Var.ini": "a=1\n", "Option B/Var.asi": PLAIN + b"B", "Option B/Var.ini": "b=1\n", "LEIA.txt": "x"})
z("pacotes/Bundle.zip", {"Primeiro/One.asi": PLAIN + b"1", "Segundo/install.xml": "<Name>Two</Name>", "Segundo/stream/t.ytd": b"t"})
z("pacotes/Evil.zip", {"../evil.asi": PLAIN})
z("pacotes/Abs.zip", {"C:/Windows/evil.asi": PLAIN})
z("pacotes/Reserved.zip", {"CON.asi": PLAIN})
z("pacotes/Dup.zip", {"Mod.asi": PLAIN, "mod.ASI": PLAIN})
z("pacotes/UnknownDll.zip", {"Thing.asi": PLAIN, "helper.dll": b"?"})
z("pacotes/Installer.zip", {"Inst/Inst.asi": PLAIN, "Inst/setup.exe": b"MZ"})
z("pacotes/Conflict.zip", {"DynamicSeasons.asi": PLAIN})
z("pacotes/Bundled loader.zip", {"Bl.asi": PLAIN, "dinput8.dll": b"other loader"})
# link simbolico dentro do zip
p = OUT + "/pacotes/Symlink.zip"
with zipfile.ZipFile(p, "w") as zf:
    zi = zipfile.ZipInfo("link.asi"); zi.external_attr = (stat.S_IFLNK | 0o777) << 16; zf.writestr(zi, "/etc/passwd")
# zip incompleto (download pela metade) e lixo
data = open(OUT + "/pacotes/ModA-1234-1-0-1700000000.zip", "rb").read()
open(OUT + "/pacotes/Partial.zip", "wb").write(data[: len(data) // 2])
open(OUT + "/pacotes/Garbage.zip", "wb").write(b"not a zip at all" * 10)
open(OUT + "/pacotes/Fake.rar", "wb").write(b"Rar!\x1a\x07\x00" + b"\x00" * 30)
# 7z de verdade com bsdtar
os.makedirs(OUT + "/src7/Seven", exist_ok=True)
open(OUT + "/src7/Seven/Seven.asi", "wb").write(PLAIN + b"7")
open(OUT + "/src7/Seven/Seven.ini", "w").write("s=1\n")
subprocess.check_call([os.environ.get("BSDTAR", "bsdtar"), "--format", "7zip", "-cf", OUT + "/pacotes/Seven.7z", "-C", OUT + "/src7", "Seven"])
# pasta extraida e asi solto com companheiro
os.makedirs(OUT + "/pacotes/FolderMod/FolderModData", exist_ok=True)
open(OUT + "/pacotes/FolderMod/FolderMod.asi", "wb").write(PLAIN + b"F")
open(OUT + "/pacotes/FolderMod/FolderModData/d.dat", "wb").write(b"d")
open(OUT + "/pacotes/Loose.asi", "wb").write(PLAIN + b"L")
open(OUT + "/pacotes/Loose.ini", "w").write("l=1\n")
print("ok")
