/*
 *  Copyright (C) 2024, Analog Devices, Inc.
 *  Released under MIT licence
 */

/**
 * \file uiomem.h
 * \brief Base functions for locating and communicating with UIO devices.
 */

#ifndef UIOMEM_UIO_H
#define UIOMEM_UIO_H

#define UIO_DEVICE_PREFIX 		"/dev/uio"
#define UIO_SCLASS_PREFIX 		"/sys/class/uio/uio"
#define UIO_SCLASS_SUFFIX 		"/maps/map"
#define UIO_CHAR_ARRAY_SIZE		256U
#define UIO_MAPS_MAX 			5U
#define UIO_DEVS_MAX 			512U
#define UIO_FILE_ACCESS 		O_RDWR /* | O_SYNC */

#ifdef __cplusplus
#include <cstddef>
extern "C" {
#endif

typedef enum uio_return_type {
	UIO_RET_SUCCESS = 0,
	UIO_RET_FILE_NOT_OPENED,
	UIO_RET_MMAP_FAILED,
	UIO_RET_NO_MEM,
	UIO_RET_ADDRESS_UNALIGNED,
	UIO_RET_WRITE_ERROR,
	UIO_RET_ACCESS_RANGE_ERROR,
	UIO_RET_NULLPTR,
	UIO_RET_RANGE_ERROR,
	UIO_RET_FILE_UNAVAILABLE,
	UIO_RET_FILE_UNREADABLE,
	UIO_RET_DEVICE_NOT_FOUND,
	UIO_RET_EMPTY_STRING,
	UIO_RET_MAX
} uio_return_t;

/**
 * \struct uio_map
 * \brief Information related to a UIO map.
 */
struct uio_map {
	char name[UIO_CHAR_ARRAY_SIZE];
	unsigned long int addr; /**< Physical address */
	unsigned long int size; /**< Size of map */
	unsigned long int offset; /**< Page offset from start of UIO map */
};

/**
 * \struct uio_device
 * \brief Information related to a UIO device
 */
struct uio_device {
	int idx; /**< Index in OS */
	char name[UIO_CHAR_ARRAY_SIZE];
	struct uio_map maps[UIO_MAPS_MAX];
	unsigned int no_maps; /**< Number of populated maps */
};

/**
 * \struct uio_map_file
 * \brief Representation of a UIO map to interact with for read and write
 * operations
 */
struct uio_map_file {
	int uio_fd; /**< UIO device file descriptor */
	struct uio_device dev; /**< UIO device opened in file descriptor */
	char uio_device_path[UIO_CHAR_ARRAY_SIZE]; /**< File path for UIO device */
	unsigned int map_idx; /**< UIO map index the virtual address points to */
	volatile void *map_virt_addr; /**< Virtual address for map for read/write */
	unsigned int offset; /** Offset from start of map to start of UIO offset */
	size_t map_len; /**< Length/range of virtual mapping */
};

/**
 * \fn uio_error_get_string
 * \brief Obtain an informative error string to print
 * \param error [in] Library error code to get error string for
 * \param str [out] Char array for returning the error string
 * \param len [in] Length of \p str
 * \return 0 Success
 * \return -1 Unknown error
 */
int uio_error_get_string(int error, char *str, unsigned int len);

/**
 * \fn uio_version_get_string
 * \brief Will provide a version string in the format 'x.y.z'
 * \param ver_str [out] Char array for version string.
 * \param str_len [in] Length of provided array.
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_RANGE_ERROR String array too short
 */
int uio_version_get_string(char *ver_str, int str_len);

/**
 * \fn uio_device_get
 * \brief Get the UIO device of the provided index
 * \param uio_idx [in] Index of UIO to get information about
 * \param dev [out] Pointer to where the UIO information should be stored
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_FILE_UNAVAILABLE sysfs file error
 * \return -UIO_RET_FILE_UNREADABLE sysfs read error
 * \return -UIO_RET_NULLPTR \p device was NULL
 */
int uio_device_get(unsigned int uio_idx, struct uio_device *dev);

/**
 * \fn uio_device_list
 * \brief Get a list of UIO devices
 * \param devices [in, out] Array to store UIO information
 * \param len [in] Length of provided array
 * \returns Returns the number of devices populated in the provided array
 * \return -UIO_RET_RANGE_ERROR Array has length zero
 * \return -UIO_RET_NULLPTR \p devices was NULL
*/
int uio_device_list(struct uio_device *devices, int len);

/**
 * \fn uio_device_find
 * \brief Look for a UIO device with the provided name
 * \param name [in] UIO name to look for
 * \param uio  [out] Pointer to store found UIO
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_DEVICE_NOT_FOUND Cannot find a UIO device with \p name
 * \return -UIO_RET_NO_MEM Internal allocation failure
 */
int uio_device_find(char *name, struct uio_device *uio);

/**
 * \fn uio_device_find_idx
 * \brief Look for a UIO device with the provided name and return the index
 * \param name [in] UIO name to look for
 * \return Index for UIO device
 * \return -UIO_RET_DEVICE_NOT_FOUND Cannot find a UIO device with \p name
 * \return -UIO_RET_EMPTY_STRING String was empty
 * \return -UIO_RET_NO_MEM Internal allocation failure
 */
int uio_device_find_idx(char *name);

/**
 * \fn uio_device_find_by_address
 * \brief Look for a UIO device with the provided finite address
 * \param addr [in] finite address
 * \param uio  [out] Pointer to store found UIO
 * \param map_idx [out] Pointer to store found UIO map index
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_DEVICE_NOT_FOUND Cannot find a UIO device with \p name
 * \return -UIO_RET_NO_MEM Internal allocation failure
 */
int uio_device_find_by_address(unsigned long addr, struct uio_device *uio, unsigned int *map_idx);

/**
 * \fn uio_device_open
 * \brief Open the specified UIO device
 * \param map_f [out] Data structure for the UIO map
 * \param uio_idx [in] Index of UIO device in the OS
 * \param map_idx [in] Index of map within a UIO device
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_FILE_NOT_OPENED could not open UIO device file, see 'errno'
 * \return -UIO_RET_MMAP_FAILED could not mmap() to virtual address, see 'errno'
 * \return -UIO_RET_NULLPTR \p map_f was NULL
 * \return -UIO_RET_FILE_UNAVAILABLE sysfs read error
 */
int uio_device_open(struct uio_map_file *map_f, unsigned int uio_idx, unsigned int map_idx);

/**
 * \fn uio_device_close
 * \brief Close the specified map
 * \param map_f [in] Data structure for a UIO map
 */
void uio_device_close(struct uio_map_file *map_f);

/**
 * \fn uio_device_read
 * \brief Read from \p addr to return in \p value.
 * \param map_f [in] Data structure for the UIO map
 * \param addr [in] Read address
 * \param value [out] Pointer to store read value
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_NULLPTR \p map_f, \p addr, \p value, or map_f->map_virt_addr is NULL.
 * \return -UIO_RET_ADDRESS_UNALIGNED \p addr not 4-byte aligned.
 * \return -UIO_RET_ACCESS_RANGE_ERROR \p addr is outside the valid address range.
 */
int uio_device_read(struct uio_map_file *map_f, const unsigned long *addr, unsigned int *value) ;

/**
 * \fn uio_device_read_range
 * \brief Read registers from \p addr with \p range length to \p dst.
 * \param map_f [in] Data structure for the UIO map
 * \param addr [in] Read address
 * \param len [in] Length of address range to read
 * \param dst [out] Pointer to store read values
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_NULLPTR \p map_f, \p addr, \p dst, or map_f->map_virt_addr is NULL.
 * \return -UIO_RET_ADDRESS_UNALIGNED \p addr or \p len not 4-byte aligned.
 * \return -UIO_RET_ACCESS_RANGE_ERROR \p addr is outside the valid address range.
 */
int uio_device_read_range(struct uio_map_file *map_f, const unsigned long *addr, unsigned long len, unsigned int *dst);

/**
 * \fn uio_device_write
 * \brief Write \p value to \p addr and read back that value was written correctly.
 * \param map_f [in] Data structure for the UIO map
 * \param addr [in] Write address
 * \param value [in] Pointer to write value
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_NULLPTR \p map_f, \p addr, \p value, or map_f->map_virt_addr is NULL.
 * \return -UIO_RET_ADDRESS_UNALIGNED \p addr not 4-byte aligned.
 * \return -UIO_RET_WRITE_ERROR Read-back post write didn't match.
 * \return -UIO_RET_ACCESS_RANGE_ERROR \p addr is outside the valid address range.
 */
int uio_device_write(struct uio_map_file *map_f, const unsigned long *addr, const unsigned int *value);

/**
 * \fn uio_read
 * \brief Read the value from the address relative to the base address for a map
 * \note This functions  is intended for use in simple applications with
 * one-time accesses to registers.
 * \param uio_idx [in] Index of UIO device in the OS
 * \param map_idx [in] Index of map within a UIO device
 * \param addr [in] Read address
 * \param value [out] Pointer to store read value
 * \return UIO_RET_SUCCESS on success * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_ADDRESS_UNALIGNED Address not 4-byte aligned.
 * \return -UIO_RET_ACCESS_RANGE_ERROR \p addr is outside the valid address range.
 */
int uio_read(unsigned int uio_idx, unsigned int map_idx, const unsigned long *addr, unsigned int *value);

/**
 * \fn uio_write
 * \brief Write a value to the address relative to the base address for a map
 * \note This functions  is intended for use in simple applications with
 * one-time accesses to registers.
 * \param uio_idx [in] Index of UIO device in the OS
 * \param map_idx [in] Index of map within a UIO device
 * \param addr [in] Write address
 * \param value [in] Pointer to write value
 * \return UIO_RET_SUCCESS on success
 * \return -UIO_RET_ADDRESS_UNALIGNED Address not 4-byte aligned.
 * \return -UIO_RET_WRITE_ERROR Read-back post write didn't match.
 * \return -UIO_RET_ACCESS_RANGE_ERROR \p addr is outside the valid address range.
 */
int uio_write(unsigned int uio_idx, unsigned int map_idx, const unsigned long *addr, const unsigned int *value);

#ifdef __cplusplus
}
#endif

#endif //UIOMEM_UIO_H
