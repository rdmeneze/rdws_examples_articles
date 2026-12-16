cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(caixa_preta)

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

target_include_directories(app PRIVATE ${emb_lib_SOURCE_DIR}/modules)
target_sources(app PRIVATE
  src/crash.c
  src/falhas.c
  src/main.c
  src/watchdog.c
  ${emb_lib_SOURCE_DIR}/modules/emblib_crash_record.c
  ${emb_lib_SOURCE_DIR}/modules/string_builder.c
)
