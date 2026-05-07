/*
 *  Copyright (C) 2024, Analog Devices, Inc.
 *  Released under MIT licence
 */

/**
 * \file uiomem_exe.c
 * \brief Executable to communicate with UIO devices
 *
 * See function 'print_help()' for usage instructions.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#include "include/uiomem.h"

typedef enum return_type {
	UIOMEM_RET_SUCCESS = 0,
	UIOMEM_RET_UNKNOWN_CMD,
	UIOMEM_RET_TOO_MANY_ARGS,
	UIOMEM_RET_TOO_FEW_ARGS,
	UIOMEM_RET_DEVICE_NOT_FOUND,
	UIOMEM_RET_ADDR_ALIGN,
	UIOMEM_RET_SYSFS_READ_ERROR,
	UIOMEM_RET_INTERNAL_ERROR,
	UIOMEM_RET_RANGE_ERROR,
	UIOMEM_RET_WRITE_ERROR,
	UIOMEM_RET_READ_ERROR,
	UIOMEM_RET_MAX
} return_type_t;

typedef enum command_type {
	UIOMEM_CMD_UNKNOWN = 0,
	UIOMEM_CMD_VERSION,
	UIOMEM_CMD_HELP,
	UIOMEM_CMD_DEVICE_LIST,
	UIOMEM_CMD_PRINT_VAL_ONLY,
	UIOMEM_CMD_DEVICE_INDEX,
	UIOMEM_CMD_READ_RANGE,
	UIOMEM_CMD_NOT_A_COMMAND
} command_t;

struct cmd_entry {
	char *str;
	command_t cmd_type;
};

static bool print_val_only = 0;
static bool read_range = 0;
static unsigned long read_range_size = 0;

struct cmd_entry cmd_map[] = {
		{"v", UIOMEM_CMD_VERSION},
		{"h", UIOMEM_CMD_HELP},
		{"l", UIOMEM_CMD_DEVICE_LIST},
		{"p", UIOMEM_CMD_PRINT_VAL_ONLY},
		{"f", UIOMEM_CMD_DEVICE_INDEX},
		{"r", UIOMEM_CMD_READ_RANGE},
};
#define UIOMEM_CMD_MAP_SIZE (sizeof(cmd_map) / sizeof(struct cmd_entry))

void print_help() {
	printf("uiomem [vhlp] [r { range }] { address } { data }\n");
	printf("uiomem [vhlp] [r { range }] { dev } { map } { address } { data }\n");
	printf("  dev     : uio index (may be omitted if only one exists)\n");
	printf("  map     : map index within uio device (may be omitted if only one exists)\n");
	printf("  address : (form 1) finite memory address (format: 0x12345678)\n");
	printf("          : (form 2) memory address within UIO range (format: 0x12345678)\n");
	printf("  data    : data to be written\n");
	printf("\n");
	printf("  note: will only work on 32-bit aligned addresses and 32-bit registers\n");
	printf("\n");
	printf("\tv)  print application version\n");
	printf("\th)  this help message\n");
	printf("\tl)  list available uios\n");
	printf("\tp)  print only read or readback value\n");
	printf("\tf)  find a device - its index will be the return value\n");
	printf("\tr)  reads a range of addresses from argument 'address' to 'range'\n");
}

void print_version() {
	int ret;
	char ver_string[10];

	ret = uio_version_get_string(ver_string, sizeof(ver_string));
	if (ret == -1) {
		printf("provided version string too short\n");
	}
	printf("uiomem version: %s\n", ver_string);
}

void print_lib_error(int err) {
	char err_str[UIO_CHAR_ARRAY_SIZE];
	uio_error_get_string(err, err_str, UIO_CHAR_ARRAY_SIZE);
	fprintf(stderr, "%s", err_str);
}

void print_device(struct uio_device *dev) {
	int i;

	printf("\tuio%d: name: %s\n", dev->idx, dev->name);
	for (i = 0; i < dev->no_maps; ++i) {
		printf("\t\tmap%i name: %s\n", i, dev->maps[i].name);
		printf("\t\tmap%i addr: 0x%08lx\n", i, dev->maps[i].addr);
		printf("\t\tmap%i size: 0x%08lx\n", i, dev->maps[i].size);
		printf("\t\tmap%i offs: 0x%08lx\n", i, dev->maps[i].offset);
	}
}

void print_device_list() {
	int i, dev_cnt;
	struct uio_device *dev, *dev_list;
	size_t mem_size = sizeof(struct uio_device) * UIO_DEVS_MAX;

	dev_list = malloc(mem_size);
	if(dev_list == NULL) {
		fprintf(stderr, "error: memory allocation failed\n");
		exit(UIOMEM_RET_INTERNAL_ERROR);
	}
	memset(dev_list, '\0', mem_size);

	dev_cnt = uio_device_list(dev_list, UIO_DEVS_MAX);
	if (dev_cnt < 0) {
		fprintf(stderr, "internal error - please report\n");
		exit(UIOMEM_RET_INTERNAL_ERROR);
	}

	printf("Accessible UIO devices:\n");
	for (i = 0; i < dev_cnt; ++i) {
		dev = &dev_list[i];
		if (strlen(dev->name) > 0) {
			print_device(dev);
		} else {
			if (i == 0)
				printf("\tnone\n");
			break;
		}
	}

	free(dev_list);
}

int find_device(char *name) {
	struct uio_device uio;
	int ret;

	ret = uio_device_find(name, &uio);
	if(ret < 0)
		return ret;

	print_device(&uio);

	return uio.idx;
}

int read_address_range(unsigned int uio_idx, unsigned int map_idx, const unsigned long *target_addr) {
	struct uio_map_file map_f = {0 };
	unsigned int *cache;
	int ret, i;

	ret = uio_device_get(uio_idx, &map_f.dev);
	if(ret)
		return ret;

	ret = uio_device_open(&map_f, uio_idx, map_idx);
	if(ret == -UIO_RET_FILE_NOT_OPENED)  {
		print_lib_error(ret);
		return -UIOMEM_RET_DEVICE_NOT_FOUND;
	}

	cache = malloc(read_range_size);
	uio_device_read_range(&map_f, target_addr, read_range_size, cache);

	for(i = 0; i < read_range_size/4; ++i) {
		if(i % 4 == 0)
			printf("addr 0x%04x:", i*4);

		printf(" 0x%08x", cache[i]);

		if(i % 4 == 3)
			printf("\n");
	}

	if(i % 4 != 3)
		printf("\n");

	free(cache);
	uio_device_close(&map_f);

	return UIOMEM_RET_SUCCESS;
}

command_t str_to_cmd(const char *string) {
	int i = 0, ret;
	command_t cmd = UIOMEM_CMD_NOT_A_COMMAND;

	if (string[0] == '-') {
		cmd = UIOMEM_CMD_UNKNOWN;

		do {
			ret = strncmp(cmd_map[i].str, &string[1], 1);
			if (ret == 0)
				cmd = cmd_map[i].cmd_type;

			++i;
		} while (cmd == UIOMEM_CMD_UNKNOWN && i < UIOMEM_CMD_MAP_SIZE);
	}

	return cmd;
}

int parse_args(int argc, char **argv, unsigned int *lower, unsigned int *upper) {
	int i, ret;
	command_t cmd;

	*lower = *upper = 0;

	for (i = 1; i < argc; ++i) {
		cmd = str_to_cmd(argv[i]);

		/* Add actions for commands here. */
		switch (cmd) {
			case UIOMEM_CMD_UNKNOWN:
				fprintf(stderr, "Unknown command '%s'\n", argv[i]);
				return -UIOMEM_RET_UNKNOWN_CMD;
			case UIOMEM_CMD_HELP:
				print_help();
				exit(UIOMEM_RET_SUCCESS);
			case UIOMEM_CMD_VERSION:
				print_version();
				exit(UIOMEM_RET_SUCCESS);
			case UIOMEM_CMD_DEVICE_LIST:
				print_device_list();
				exit(UIOMEM_RET_SUCCESS);
			case UIOMEM_CMD_PRINT_VAL_ONLY:
				print_val_only = true;
				break;
			case UIOMEM_CMD_DEVICE_INDEX:
				if(i + 1 >= argc) {
					fprintf(stderr, "error: -f requires a device name argument\n");
					exit(UIOMEM_RET_TOO_FEW_ARGS);
				}
				ret = find_device(argv[++i]);
				if(ret >= 0) {
					exit(ret);
				} else {
					fprintf(stderr, "error: device not found\n");
					exit(UIOMEM_RET_DEVICE_NOT_FOUND);
				}
			case UIOMEM_CMD_READ_RANGE:
				if(i + 1 >= argc) {
					fprintf(stderr, "error: -r requires a range argument\n");
					exit(UIOMEM_RET_TOO_FEW_ARGS);
				}
				read_range = true;
				read_range_size = strtoul(argv[++i], NULL, 0);
				if(read_range_size % 4 != 0) {
					fprintf(stderr, "error: range not 4-byte aligned\n");
					exit(UIOMEM_RET_ADDR_ALIGN);
				}
				break;
			default:
				if(*lower == 0)
					*lower = i;
				*upper = i;
				break;
		}
	}

	if(read_range && print_val_only) {
		fprintf(stderr, "error: incompatible args 'r' and 'p'\n");
		exit(UIOMEM_RET_TOO_MANY_ARGS);
	}

	return UIOMEM_RET_SUCCESS;
}

static int check_arg_length(unsigned int start, unsigned int end) {
	unsigned int args;

	if (start == 0 && end == 0)
		args = 0;
	else
		args = end - start + 1;

	if (args < 1) {
		fprintf(stderr, "error: too few args\n\n");
		print_help();
		exit(UIOMEM_RET_TOO_FEW_ARGS);
	}
	if (args > 4) {
		fprintf(stderr, "error: too many args\n\n");
		print_help();
		exit(UIOMEM_RET_TOO_MANY_ARGS);
	}

	return args;
}

int main(int argc, char **argv) {
	int ret;
	struct uio_device uio_dev;
	unsigned int uio_idx, map_idx, value;
	unsigned long target_addr, finite_addr;
	unsigned int read_back;
	unsigned int lower_arg, upper_arg, arg, num_args;
	bool write;

	ret = parse_args(argc, argv, &lower_arg, &upper_arg);
	if (ret < 0)
		exit(-ret);  /* parse_args returns negative codes; negate to get positive exit status */

	num_args = check_arg_length(lower_arg, upper_arg);
	write = num_args % 2 == 0;
	arg = lower_arg;

	if (num_args > 2) {
		uio_idx = strtoul(argv[arg++],NULL,0);
		if(uio_idx >= UIO_DEVS_MAX){
			fprintf(stderr, "error: exceeds max number of uios (%d)\n", UIO_DEVS_MAX);
			return UIOMEM_RET_RANGE_ERROR;
		}

		map_idx = strtoul(argv[arg++],NULL,0);
		if(map_idx >= UIO_MAPS_MAX){
			fprintf(stderr, "error: exceeds max number of uio maps (%d)\n", UIO_MAPS_MAX);
			return UIOMEM_RET_RANGE_ERROR;
		}
	}

	target_addr = strtoul(argv[arg++],NULL,0);
	if(target_addr % 4 != 0) {
		fprintf(stderr, "error: address 0x%lx must be u32 (4 bytes) aligned.\n", target_addr);
		exit(UIOMEM_RET_ADDR_ALIGN);
	}

	if(write)
		value = strtoul(argv[arg],NULL,0);

	/* If target_addr is a finite address, find the uio device */
	if(num_args <= 2) {
		finite_addr = target_addr;

		ret = uio_device_find_by_address(finite_addr, &uio_dev, &map_idx);
		if (ret < 0) {
			fprintf(stderr, "error: could not find uio device for address: 0x%lx\n", finite_addr);
			exit(UIOMEM_RET_DEVICE_NOT_FOUND);
		}

		target_addr = finite_addr - uio_dev.maps[map_idx].addr - uio_dev.maps[map_idx].offset;
		uio_idx = uio_dev.idx;
	} else {
		ret = uio_device_get(uio_idx, &uio_dev);
		if (ret == -1) {
			fprintf(stderr, "error: could not find uio device at index: %d\n", uio_idx);
			exit(UIOMEM_RET_DEVICE_NOT_FOUND);
		} else if (ret == -2) {
			fprintf(stderr, "error: could not read from uio device at index: %d\n", uio_idx);
			exit(UIOMEM_RET_SYSFS_READ_ERROR);
		}

		finite_addr = uio_dev.maps[map_idx].addr + uio_dev.maps[map_idx].offset + target_addr;
	}

	if(read_range) {
		if(read_range_size > uio_dev.maps[map_idx].size) {
			fprintf(stderr, "error: read range is larger than size of map (range: 0x%lx, map: 0x%lx)\n",
				   read_range_size, uio_dev.maps[map_idx].size);
			exit(UIOMEM_RET_RANGE_ERROR);
		}

		ret = read_address_range(uio_idx, map_idx, &target_addr);
		exit(ret);
	}

	if(!write) {
		ret = uio_read(uio_idx, map_idx, &target_addr, &value);
		if (ret) {
			print_lib_error(ret);
			exit(UIOMEM_RET_READ_ERROR);
		}

		if(!print_val_only)
			printf("from addr: 0x%lx (finite addr: 0x%lx) \tread: 0x%x\n", target_addr, finite_addr, value);
		else
			printf("0x%x\n", value);
	} else {
		ret = uio_write(uio_idx, map_idx, &target_addr, &value);
		if (ret == -UIO_RET_WRITE_ERROR) {
			print_lib_error(ret);
		} else if (ret) {
			print_lib_error(ret);
			exit(UIOMEM_RET_WRITE_ERROR);
		}

		ret = uio_read(uio_idx, map_idx, &target_addr, &read_back);
		if (ret) {
			print_lib_error(ret);
			exit(UIOMEM_RET_READ_ERROR);
		}

		if(!print_val_only) {
			printf("to addr: 0x%lx (finite addr: 0x%lx) \twrite: 0x%x\n", target_addr, finite_addr, value);
			printf("readback from addr: 0x%lx (finite addr: 0x%lx) \tread: 0x%x\n", target_addr, finite_addr, read_back);
		} else
			printf("0x%x\n", read_back);
	}

	return ret;
}

