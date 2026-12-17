# Rocket Goals, um jogo original para Xbox 360 feito com xsdk.
cmake_minimum_required(VERSION 3.25)
project(rocket_goals C)

add_executable(rocket_goals main.c)
set_target_properties(rocket_goals PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
# Sem -Werror por enquanto, pra um aviso do compilador nao quebrar o build.
target_compile_options(rocket_goals PRIVATE -Wall -Wextra)
xsdk_add_xex(rocket_goals)
