"""Link the offline capture tool against an existing MSVC Release engine build.

First build the repository's ssa_native_vulkan_check target with Vulkan enabled.
Use the build belonging to these sources; do not combine unrelated revisions.
"""
from pathlib import Path
import argparse
import os
import subprocess
import xml.etree.ElementTree as ET

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--export', action='store_true', help='Export frozen world geometry and artwork instead of a camera film')
    parser.add_argument('--visual-studio', type=Path, help='Installation directory; otherwise locate with vswhere')
    args = parser.parse_args()
    build, output = args.build.resolve(), args.output.resolve()
    source = Path(__file__).resolve().parents[2]
    output.mkdir(parents=True, exist_ok=True)
    vs = args.visual_studio
    if not vs:
        where = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
        vs = Path(subprocess.check_output([str(where), '-latest', '-products', '*', '-requires',
                  'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'], text=True).strip())
    setup = vs / 'Common7/Tools/VsDevCmd.bat'
    if not setup.is_file():
        raise RuntimeError('MSVC tools were not found; pass --visual-studio')
    ns = {'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
    project = ET.parse(build / 'ssa_native_vulkan_check.vcxproj')
    dependencies = next(e.text for e in project.findall('.//m:AdditionalDependencies', ns) if e.text.startswith('Release'))
    libraries = [str(build / path) if '\\' in path else path for path in dependencies.split(';') if path and not path.startswith('%(')]
    name = 'export' if args.export else 'capture'
    arguments = ['/nologo', '/O2', '/MD', '/std:c11', '/D_CRT_SECURE_NO_WARNINGS',
                 '/I'+str(source / 'include'), '/I'+str(source / 'platform/win32'),
                 *(['/DSSA_HERO_EXPORT'] if args.export else []),
                 str(source / 'tools/site_hero/capture.c'), '/Fo'+str(output / (name+'.obj')),
                 '/Fe'+str(output / (name+'.exe')), '/link', *libraries]
    response = output / 'capture.rsp'
    response.write_text('\n'.join('"'+arg+'"' for arg in arguments), encoding='utf-8')
    command = output / 'compile.cmd'
    command.write_text(f'@echo off\ncall "{setup}" -arch=x64 -host_arch=x64 >nul\nif errorlevel 1 exit /b 1\ncl @"{response}"\n', encoding='utf-8')
    result = subprocess.run(['cmd', '/d', '/c', str(command)], cwd=output, capture_output=True)
    (output / 'compile.log').write_bytes(result.stdout + result.stderr)
    print(result.stdout.decode('utf-8', errors='replace'))
    raise SystemExit(result.returncode)

if __name__ == '__main__':
    main()
