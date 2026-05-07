/*
 *  Copyright (C) 2024, Analog Devices, Inc.
 *  Released under MIT licence
 */

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <errno.h>
#include <stdint.h>
#include "uiomem.h"
#include "uiomem-version.h"

/**
 * \file uiomem.c
 * \brief Base functions for locating and communicating with UIO devices.
 */

int uio_version_get_string(char *ver_str, int str_len) {
	if(str_len < sizeof(UIO_VERSION))
		return -UIO_RET_RANGE_ERROR;

	strncpy(ver_str, UIO_VERSION, str_len);

	return UIO_RET_SUCCESS;
}

int uio_get_var(char *dir_path, char *var_name, char *dest) {
	FILE *fd;
	char path[UIO_CHAR_ARRAY_SIZE] = {'\0'};

	snprintf(path, UIO_CHAR_ARRAY_SIZE, "%s/%s", dir_path, var_name);
	memset(dest, '\0', UIO_CHAR_ARRAY_SIZE);

	fd = fopen(path, "r");
	if (fd == NULL)
		return -UIO_RET_FILE_UNAVAILABLE;

	if(fgets(dest, UIO_CHAR_ARRAY_SIZE, fd) == NULL) {
		fclose(fd);
		return -UIO_RET_FILE_UNREADABLE;
	}

	fclose(fd);

	/* Strip trailing whitespace/newlines left by fgets() when reading sysfs files */
	{
		size_t len = strlen(dest);
		while(len > 0 && (dest[len - 1] == '\n' || dest[len - 1] == '\r' || dest[len - 1] == ' ' || dest[len - 1] == '\t'))
			dest[--len] = '\0';
	}

	return UIO_RET_SUCCESS;
}

int uio_map_get(struct uio_map *map, char *uio_path, int map_idx) {
	char map_dir_path[UIO_CHAR_ARRAY_SIZE] = {'\0'};
	char read_line[UIO_CHAR_ARRAY_SIZE] = {'\0'};
	int ret;

	snprintf(map_dir_path, UIO_CHAR_ARRAY_SIZE, "%s%s%d", uio_path, UIO_SCLASS_SUFFIX, map_idx);

	ret = uio_get_var(map_dir_path, "name", map->name);
	if(ret < 0)
		return ret;

	ret = uio_get_var(map_dir_path, "addr", read_line);
	if(ret < 0)
		return ret;
	map->addr = strtoul(read_line, NULL, 0);

	memset(read_line, 0, UIO_CHAR_ARRAY_SIZE);
	ret = uio_get_var(map_dir_path, "offset", read_line);
	if(ret < 0)
		return ret;
	map->offset = strtoul(read_line, NULL, 0);

	memset(read_line, 0, UIO_CHAR_ARRAY_SIZE);
	ret = uio_get_var(map_dir_path, "size", read_line);
	if(ret < 0)
		return ret;
	map->size = strtoul(read_line, NULL, 0);

	return UIO_RET_SUCCESS;
}

int uio_device_get(unsigned int uio_idx, struct uio_device *dev) {
	char uio_dir_path[UIO_CHAR_ARRAY_SIZE] = {'\0'};
	int ret, i;

	if (dev == NULL)
		return -UIO_RET_NULLPTR;

	snprintf(uio_dir_path, UIO_CHAR_ARRAY_SIZE, "%s%d", UIO_SCLASS_PREFIX, uio_idx);

	ret = uio_get_var(uio_dir_path, "name", dev->name);
	if(ret < 0)
		return ret;

	dev->idx = uio_idx;

	i = 0;
	do {
		ret = uio_map_get(&dev->maps[i], uio_dir_path, i);
		if (ret < 0)
			break;

		++i;
	} while(i < UIO_MAPS_MAX);

	dev->no_maps = i;

	return UIO_RET_SUCCESS;
}

int uio_device_list(struct uio_device *devices, int len) {
	int i, ret;

	if (len <= 0)
		return -UIO_RET_RANGE_ERROR;

	if (devices == NULL)
		return -UIO_RET_NULLPTR;

	i = 0;
	do {
		ret = uio_device_get(i,devices+i);
		if (ret < 0)
			break;

		++i;
	} while(i < len);

	return i;
}

int uio_device_open(struct uio_map_file *map_f, unsigned int uio_idx, unsigned int map_idx) {
	void *base;

	if(map_f == NULL)
		return -UIO_RET_NULLPTR;

	if(map_idx >= UIO_MAPS_MAX || map_idx >= map_f->dev.no_maps)
		return -UIO_RET_RANGE_ERROR;

	map_f->uio_fd = -1;
	map_f->map_len = map_f->dev.maps[map_idx].size;
	map_f->map_idx = map_idx;

	snprintf(map_f->uio_device_path, UIO_CHAR_ARRAY_SIZE, "%s%d", UIO_DEVICE_PREFIX, uio_idx);
	map_f->uio_fd = open(map_f->uio_device_path, UIO_FILE_ACCESS);
	if (map_f->uio_fd < 0)
		return -UIO_RET_FILE_NOT_OPENED;

	/* UIO devices use the page offset as a map selector, therefore we use `map_idx * getpagesize()`
	 * as the offset. */
	base = mmap(0, map_f->map_len, PROT_READ | PROT_WRITE, MAP_SHARED, map_f->uio_fd, map_idx * getpagesize());
	if(base == MAP_FAILED) {
		close(map_f->uio_fd);
		map_f->uio_fd = -1;
		return -UIO_RET_MMAP_FAILED;
	}

	map_f->map_virt_addr = base;
	map_f->offset = map_f->dev.maps[map_idx].offset;

	return UIO_RET_SUCCESS;
}

void uio_device_close(struct uio_map_file *map_f) {
	if(map_f == NULL)
		return;

	if(map_f->uio_fd >= 0)
		close(map_f->uio_fd);
	if(map_f->map_virt_addr != NULL)
		munmap((void *) map_f->map_virt_addr, map_f->map_len);
	map_f->map_virt_addr = NULL;
	map_f->map_idx = 0;
	map_f->uio_fd = -1;
	memset(map_f->uio_device_path, '\0', UIO_CHAR_ARRAY_SIZE);
}

int uio_device_read(struct uio_map_file *map_f, const unsigned long *addr, unsigned int *value) {
	volatile unsigned int *read_addr;
	unsigned long eff_addr;

	if(map_f == NULL || addr == NULL || value == NULL)
		return -UIO_RET_NULLPTR;

	if(map_f->map_virt_addr == NULL)
		return -UIO_RET_NULLPTR;

	if(*addr % 4 != 0)
		return -UIO_RET_ADDRESS_UNALIGNED;

	/* Check for overflow in offset + addr */
	if(map_f->offset > SIZE_MAX - *addr)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	eff_addr = map_f->offset + *addr;

	/* Check for overflow in (offset + addr) + sizeof(uint) */
	if(eff_addr > SIZE_MAX - sizeof(unsigned int))
		return -UIO_RET_ACCESS_RANGE_ERROR;

	/* Bounds check: the full effective access must fit within the mapped region */
	if(eff_addr + sizeof(unsigned int) > map_f->map_len)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	read_addr = (volatile unsigned int *)((volatile char *)map_f->map_virt_addr + eff_addr);
	*value = *read_addr;

	return UIO_RET_SUCCESS;
}

int uio_device_read_range(struct uio_map_file *map_f, const unsigned long *addr, unsigned long len, unsigned int *dst) {
	volatile unsigned int *read_addr;
	unsigned long eff_addr;
	unsigned long i;

	if(map_f == NULL || addr == NULL || dst == NULL)
		return -UIO_RET_NULLPTR;

	if(map_f->map_virt_addr == NULL)
		return -UIO_RET_NULLPTR;

	if(*addr % 4 != 0 || len % 4 != 0)
		return -UIO_RET_ADDRESS_UNALIGNED;

	/* Check for overflow in offset + addr */
	if(map_f->offset > SIZE_MAX - *addr)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	eff_addr = map_f->offset + *addr;

	/* Check for overflow in (offset + addr) + len */
	if(len > SIZE_MAX - eff_addr)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	/* Bounds check: the full effective access must fit within the mapped region */
	if(eff_addr + len > map_f->map_len)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	read_addr = (volatile unsigned int *)((volatile char *)map_f->map_virt_addr + eff_addr);
	i = len / 4;

	/* We use a loop here, instead of memcpy, to preserve the "volatile" qualifier and copy 32 bits per transaction */
	while(i--)
		*dst++ = *read_addr++;

	return UIO_RET_SUCCESS;
}

int uio_device_write(struct uio_map_file *map_f, const unsigned long *addr, const unsigned int *value) {
	volatile unsigned int *write_addr;
	unsigned int read_back;
	unsigned long eff_addr;

	if(map_f == NULL || addr == NULL || value == NULL)
		return -UIO_RET_NULLPTR;

	if(map_f->map_virt_addr == NULL)
		return -UIO_RET_NULLPTR;

	if(*addr % 4 != 0)
		return -UIO_RET_ADDRESS_UNALIGNED;

	/* Check for overflow in offset + addr */
	if(map_f->offset > SIZE_MAX - *addr)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	eff_addr = map_f->offset + *addr;

	/* Check for overflow in (offset + addr) + sizeof(uint) */
	if(eff_addr > SIZE_MAX - sizeof(unsigned int))
		return -UIO_RET_ACCESS_RANGE_ERROR;

	/* Bounds check: the full effective access must fit within the mapped region */
	if(eff_addr + sizeof(unsigned int) > map_f->map_len)
		return -UIO_RET_ACCESS_RANGE_ERROR;

	write_addr = (volatile unsigned int *)((volatile char *)map_f->map_virt_addr + eff_addr);
	*write_addr = *value;
	read_back = *write_addr;

	if (*value != read_back)
		return -UIO_RET_WRITE_ERROR;

	return UIO_RET_SUCCESS;
}

int uio_read(unsigned int uio_idx, unsigned int map_idx, const unsigned long *addr, unsigned int *value) {
	struct uio_map_file map_f;
	int ret;

	ret = uio_device_get(uio_idx, &map_f.dev);
	if (ret < 0)
		return ret;

	ret = uio_device_open(&map_f, uio_idx, map_idx);
	if (ret < 0)
		return ret;

	ret = uio_device_read(&map_f, addr, value);

	uio_device_close(&map_f);

	return ret;
}

int uio_write(unsigned int uio_idx, unsigned int map_idx, const unsigned long *addr, const unsigned int *value) {
	struct uio_map_file map_f;
	int ret;

	ret = uio_device_get(uio_idx, &map_f.dev);
	if (ret < 0)
		return ret;

	ret = uio_device_open(&map_f, uio_idx, map_idx);
	if (ret < 0)
		return ret;

	ret = uio_device_write(&map_f, addr, value);

	uio_device_close(&map_f);

	return ret;
}

int uio_device_find(char *name, struct uio_device *uio) {
	int cnt, idx, ret = -UIO_RET_DEVICE_NOT_FOUND;
	struct uio_device *uio_list, *list_elem;
	size_t mem_size = sizeof(struct uio_device) * UIO_DEVS_MAX;
	size_t str_len = strlen(name);

	uio_list = malloc(mem_size);
	if(uio_list == NULL)
		return -UIO_RET_NO_MEM;

	cnt = uio_device_list(uio_list, UIO_DEVS_MAX);
	if(cnt == 0) {
		free(uio_list);
		return -UIO_RET_DEVICE_NOT_FOUND;
	} else if(cnt < 0) {
		free(uio_list);
		return cnt;
	}

	for(idx = 0; idx < cnt; ++idx) {
		list_elem = uio_list+idx;
		if(strlen(list_elem->name) == str_len &&
		   !strncmp(list_elem->name, name, str_len)) {
			memcpy(uio, list_elem, sizeof(*uio));
			ret = UIO_RET_SUCCESS;
			break;
		}
	}

	free(uio_list);

	return ret;
}

int uio_device_find_idx(char *name) {
	struct uio_device uio;
	int ret;

	if(!strlen(name))
		return -UIO_RET_EMPTY_STRING;

	ret = uio_device_find(name, &uio);
	if(ret < 0)
		return ret;

	return uio.idx;
}

int uio_device_find_by_address(unsigned long addr, struct uio_device *uio,
			       unsigned int *map_idx) {
	int cnt, i, j, ret = -UIO_RET_DEVICE_NOT_FOUND;
	struct uio_device *uio_list, *list_elem;
	size_t mem_size = sizeof(struct uio_device) * UIO_DEVS_MAX;

	uio_list = malloc(mem_size);
	if(uio_list == NULL)
		return -UIO_RET_NO_MEM;

	cnt = uio_device_list(uio_list, UIO_DEVS_MAX);
	if(cnt == 0) {
		free(uio_list);
		return -UIO_RET_DEVICE_NOT_FOUND;
	} else if(cnt < 0) {
		free(uio_list);
		return cnt;
	}

	for(i = 0; i < cnt; ++i) {
		list_elem = uio_list+i;
		for(j = 0; j < list_elem->no_maps; j++) {
			if(addr >= list_elem->maps[j].addr + list_elem->maps[j].offset &&
			   addr < list_elem->maps[j].addr + list_elem->maps[j].size) {
				memcpy(uio, list_elem, sizeof(*uio));
				*map_idx = j;
				ret = UIO_RET_SUCCESS;
				goto done;
			}
		}
	}

done:
	free(uio_list);

	return ret;
}

int uio_error_get_string(int ret, char *str, unsigned int len) {
	char const *err_str;

	ret = abs(ret);
	if (ret >= UIO_RET_MAX)
		return -1;

	/* TODO Cover all errors */
	switch (ret) {
		case UIO_RET_FILE_NOT_OPENED:
			err_str = strerror(errno);
			snprintf(str, len, "could not open file: %s\n", err_str);
			break;
		case UIO_RET_NO_MEM:
			err_str = strerror(errno);
			snprintf(str, len, "could not allocate memory: %s\n", err_str);
			break;
		case UIO_RET_MMAP_FAILED:
			err_str = strerror(errno);
			snprintf(str, len, "could not map memory: %s\n", err_str);
			break;
		case UIO_RET_FILE_UNAVAILABLE:
			err_str = strerror(errno);
			snprintf(str, len, "could not open file: %s\n", err_str);
			break;
		case UIO_RET_FILE_UNREADABLE:
			snprintf(str, len, "could not read from sysfs uio file\n");
			break;
		case UIO_RET_WRITE_ERROR:
			snprintf(str, len, "read back value does not match the written value\n");
			break;
		case UIO_RET_ACCESS_RANGE_ERROR:
			snprintf(str, len, "address provided is outside a map range\n");
			break;
		default:
			printf("unknown libuiomem error: %d\n", ret);
			break;
	}

	return 0;
}
