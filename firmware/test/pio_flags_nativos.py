# Script extra do PlatformIO (envs native_asan e native_cov): repete no
# linker as opções de sanitizer e de cobertura que o build_flags só passa ao
# compilador, e tira o -std=gnu++17 dos arquivos C (a Unity é C).
Import("env")  # noqa: F821  (injetado pelo SCons)

flags = []
for f in env.get("CCFLAGS", []):  # noqa: F821
    s = str(f)
    if s.startswith("-fsanitize") or s == "--coverage" or s.startswith("-fno-sanitize"):
        flags.append(s)
env.Append(LINKFLAGS=flags)  # noqa: F821

# -std=gnu++17 vale só para C++: no C (unity.c) o gcc avisa, e com -Werror
# o aviso viraria erro.
ccflags = [f for f in env.get("CCFLAGS", []) if str(f) != "-std=gnu++17"]  # noqa: F821
env.Replace(CCFLAGS=ccflags)  # noqa: F821
env.Append(CXXFLAGS=["-std=gnu++17"])  # noqa: F821
