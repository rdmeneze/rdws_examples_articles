/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include "armazenamento.h"

#include <zephyr/device.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/kvss/nvs.h>
#include <zephyr/storage/flash_map.h>

/* Os identificadores das entradas do NVS */
enum {
	ID_BOOT = 1,
	ID_EVENTO = 2,
};

static struct nvs_fs nvs;

int armazenamento_init(void)
{
	struct flash_pages_info pagina;

	nvs.flash_device = PARTITION_DEVICE(storage_partition);
	if (!device_is_ready(nvs.flash_device)) {
		return -ENODEV;
	}
	nvs.offset = PARTITION_OFFSET(storage_partition);

	const int rc = flash_get_page_info_by_offs(nvs.flash_device, nvs.offset, &pagina);

	if (rc != 0) {
		return rc;
	}
	/* Um setor do NVS por página da flash, ocupando a partição inteira */
	nvs.sector_size = pagina.size;
	nvs.sector_count = PARTITION_SIZE(storage_partition) / pagina.size;
	return nvs_mount(&nvs);
}

uint32_t armazenamento_contar_boot(void)
{
	uint32_t boot = 0;

	if (!nvs.ready) {
		return 0;
	}
	/* Na primeira vez a entrada não existe, e a contagem começa do zero */
	if (nvs_read(&nvs, ID_BOOT, &boot, sizeof(boot)) != sizeof(boot)) {
		boot = 0;
	}
	boot++;
	(void)nvs_write(&nvs, ID_BOOT, &boot, sizeof(boot));
	return boot;
}

int armazenamento_guardar_evento(const struct crash_evento *evento)
{
	if (!nvs.ready) {
		return -ENODEV;
	}
	const ssize_t n = nvs_write(&nvs, ID_EVENTO, evento, sizeof(*evento));

	/* 0 quer dizer que o conteúdo já era igual, e nada foi escrito */
	return (n == sizeof(*evento) || n == 0) ? 0 : (n < 0 ? (int)n : -EIO);
}

bool armazenamento_ler_evento(struct crash_evento *evento)
{
	if (!nvs.ready || nvs_read(&nvs, ID_EVENTO, evento, sizeof(*evento)) != sizeof(*evento)) {
		return false;
	}
	/* O registro guardado leva o próprio magic e CRC, e um evento corrompido não sai daqui */
	return emblib_crash_record_is_valid(&evento->registro);
}

int armazenamento_apagar_evento(void)
{
	return nvs.ready ? nvs_delete(&nvs, ID_EVENTO) : -ENODEV;
}
