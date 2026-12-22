cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(tirando_o_registro)

# O registro de falha é o mesmo da série "Diagnóstico de falhas no Cortex-M". O commit é o da tag
# crash-diag-v1. SOURCE_SUBDIR aponta para uma pasta que não existe de propósito: só queremos os
# fontes, sem o CMakeLists.txt da biblioteca, que traz o GoogleTest.
include(FetchContent)
FetchContent_Declare(emb_lib
  GIT_REPOSITORY https://github.com/rdmeneze/emb_lib.git
  GIT_TAG b3784a2363a14d605648398274cb465d826d6f60
  SOURCE_SUBDIR so-os-fontes
)
FetchContent_MakeAvailable(emb_lib)

# O Zephyr liga com --build-id=none, e a última opção vence. O build_id.ld põe a nota na flash
zephyr_ld_options(${LINKERFLAGPREFIX},--build-id=sha1)
zephyr_linker_sources(RODATA src/build_id.ld)

# O hash cobre o ELF inteiro, inclusive o debug, que guarda o caminho da pasta de build. Sem isto, o
# mesmo código compilado em outra pasta, como num CI, sai com outro build ID
zephyr_compile_options(-ffile-prefix-map=${CMAKE_BINARY_DIR}=BUILD)

# Um PC só leva à linha certa com o ELF da mesma build, e o próximo build sobrescreve o atual
add_custom_target(guardar_elf ALL
  COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/guardar_elf.py
          ${ZEPHYR_BINARY_DIR}/zephyr.elf
  VERBATIM)
add_dependencies(guardar_elf zephyr_final)

target_include_directories(app PRIVATE ${emb_lib_SOURCE_DIR}/modules)
target_sources(app PRIVATE
  src/armazenamento.c
  src/boot_loop.c
  src/build_id.c
  src/crash.c
  src/envio.c
  src/falhas.c
  src/main.c
  src/watchdog.c
  ${emb_lib_SOURCE_DIR}/modules/emblib_crash_record.c
  ${emb_lib_SOURCE_DIR}/modules/string_builder.c
)
