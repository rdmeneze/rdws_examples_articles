/* A nota do GNU build ID na flash, para o firmware ler em tempo de execução (src/build_id.c) */
. = ALIGN(4);
__build_id_inicio = .;
KEEP(*(.note.gnu.build-id))
__build_id_fim = .;
