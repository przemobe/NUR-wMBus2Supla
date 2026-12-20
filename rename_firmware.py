Import("env")

# Pobierz nazwę aktualnie budowanego środowiska z platformio.ini (np. esp32dev)
env_name = env["PIOENV"]

# Ustaw nową nazwę dla pliku wyjściowego (bez rozszerzenia)
env.Replace(PROGNAME=f"{env_name}_firmware")
