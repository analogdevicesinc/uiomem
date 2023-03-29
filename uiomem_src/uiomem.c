/*
 *  Copyright (C) 2022~2023, Analog Devices, Inc.
 * uiomem.c is updated from devmem2.c, but using the /dev/uio0/1/2 drivers.
 * It is a simple program to read/write from/to locations in memory ranges of:
 * 0xF900 0000 ~ 0xF920 0000 (uio0: Stratix 10/Agilex).
 * 0x2000 0000 ~ 0x3000 0000 (uio1: DDR memory, Kerberos/Styx)
 * 0x9000 0000 ~ 0x9002 0000 (uio2: Ethernet block, samana-on-styx)
 *
 *  Copyright (C) 2000, Jan-Derk Bakker (jdb@lartmaker.nl)
 *
 *
 * This software has been developed for the LART computing board
 * (http://www.lart.tudelft.nl/). The development has been sponsored by
 * the Mobile MultiMedia Communications (http://www.mmc.tudelft.nl/)
 * and Ubiquitous Communications (http://www.ubicom.tudelft.nl/)
 * projects.
 *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <ctype.h>
#include <termios.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <pthread.h>

#define FATAL do { fprintf(stderr, "Error at line %d, file %s (%d) [%s]\n", \
  __LINE__, __FILE__, errno, strerror(errno)); exit(1); } while(0)
 
#define MAP_SIZE 0x04UL /*one time 4 bytes read*/
#define MAP_MASK (MAP_SIZE - 1)
#define VERSION "0.6"
#define UIO_DRIVER_PRE "/dev/uio"
#define UIO_SCLASS_PRE "/sys/class/uio/uio"
#define UIO_SCLASS_SUF "/maps/map0/"
#define ADI_CHAR_ARRAY_MAX 256U
#define ADI_UIO_NUM_MAX 16U

typedef struct uio_info{
    unsigned long int addr;
    unsigned long int size;
}uio_info_t;

/*reading files for uiox' addr/size. Files are in hex format:
/sys/class/uio/uiox/map/map0/addr
/sys/class/uio/uiox/map/map0/size
*/
static long int uio_read_addr_size(char *uio_i,char *f_name){
    char f_path_name[ADI_CHAR_ARRAY_MAX + 1] = {'\0'};
    char first_line[ADI_CHAR_ARRAY_MAX + 1] = {'\0'};
    FILE *fd;
    long int value;

    if (uio_i == NULL || f_name == NULL) {/*invalid argument*/
        return -1;
    }

    /*parepare full file name with absolute path to f_path_name*/
	strncpy(f_path_name,UIO_SCLASS_PRE,ADI_CHAR_ARRAY_MAX);
	strncat(f_path_name,uio_i,ADI_CHAR_ARRAY_MAX);
	strncat(f_path_name,UIO_SCLASS_SUF,ADI_CHAR_ARRAY_MAX);
	strncat(f_path_name,f_name,ADI_CHAR_ARRAY_MAX);

    fd = fopen(f_path_name, "r");
	if (fd < 0) {/*file open failed*/
        printf("Error: opening %s failed.\n",f_path_name); 
        return -1;
    }

    if(fgets(first_line, ADI_CHAR_ARRAY_MAX + 1, fd) == NULL){
        printf("Error: uio%s's %s content is empty or reading failed.\n",\
        uio_i,f_name); 
        return -1;
    } 
    fclose(fd);

	value = strtol(first_line, NULL, 0);
	printf("%s: 0x%lx\n",f_name,value);

    return value;
}

int main(int argc, char **argv) {
    int fd,ret = 0;
    volatile void *map_base, *virt_addr; 
    unsigned int read_result, writeval_l;
    unsigned long int target = 0;
    unsigned long int map_mask = 0;
    unsigned long int map_size = 0;
    char driver[ADI_CHAR_ARRAY_MAX + 1] = {'\0'};
    char uio_i[ADI_CHAR_ARRAY_MAX + 1] = {'\0'};
    uio_info_t uios[ADI_UIO_NUM_MAX];
    int i = 0,uion_max = -1;
    long int value = 0;

    printf("\nuiomem version %s\n",VERSION); 

    if(argc != 2 && argc != 3)
    {
        printf("Error: uiomem needs 1(rd) or 2(wr) arguments.\n"); 
        ret= -1; goto exit_app;
    }

	do{
        /* check availability of /dev/uiox */
        strncpy(driver,UIO_DRIVER_PRE,ADI_CHAR_ARRAY_MAX);
        sprintf(uio_i, "%d", i);
        strncat(driver, uio_i,ADI_CHAR_ARRAY_MAX);
		fd = open(driver, O_RDONLY);
		if (fd < 0) {/*no more uios*/
			break;
		}
		close(fd);

		if(i == ADI_UIO_NUM_MAX){
			printf("Warning:no more than %d uio devices are not supported!",\
			ADI_UIO_NUM_MAX);
			break;
		}

		/*fetch uiox's profile: addr and size*/
		value = uio_read_addr_size(uio_i, "addr");
		if(value < 0){
			printf("Error: Reading uio%s's addr.",uio_i);
			ret= -1; goto exit_app;
		}else{
			uios[i].addr = (unsigned long int)value;
		}

		value = uio_read_addr_size(uio_i, "size");
		if(value < 0){
			printf("Error: Reading uio%s's size.",uio_i);
			ret= -1; goto exit_app;
		}else{
			uios[i].size = (unsigned long int)value;
		}

		uion_max = i;
		i++;
	}while(1);

    if(uion_max < 0)
    {
        printf("Error: No uio devices found.\n"); 
        ret= -1; goto exit_app;
    }

    target = strtoul(argv[1], NULL, 16);
	for(i = 0; i <= uion_max; i++){
        /* check target in range */
		if(target >= uios[i].addr && target < uios[i].addr + uios[i].size)
		{
			strncpy(driver,UIO_DRIVER_PRE,ADI_CHAR_ARRAY_MAX);
			sprintf(uio_i, "%d", i);
			strncat(driver, uio_i,ADI_CHAR_ARRAY_MAX);
			map_size = uios[i].size;
			break;
		}
	}

    if(map_size == 0){
        printf("Error: address 0x%lx is out of ranges.\n",target); 
        ret= -2; goto exit_app;
    }

    if(target % 4 != 0)
    {
        printf("Error: address 0x%lx must be u32(4 bytes) aligned.\n",target); 
        ret= -3; goto exit_app;
    }
	
    map_mask = map_size - 1;
    printf("driver is: %s, accessing target reg = 0x%lx .\n",driver,target); 

    if(argc == 3){
        writeval_l = strtoul(argv[2], NULL, 16);
        printf("write value is: 0x%x\n", writeval_l);
    }

    if((fd = open(driver, O_RDWR /*| O_SYNC*/ )) == -1) FATAL;
    printf("%s opened.\n",driver);  
    fflush(stdout);
    
    /* Map the lw_h2f bridge */
    map_base = (volatile void *)mmap(0, map_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if((void *)map_base == (void *) -1) FATAL;
    printf("Memory mapped at address %p.\n", map_base); 
    fflush(stdout);

    virt_addr = map_base + (target & map_mask);
    printf("virt_addr: 0x%lx\n", (unsigned long int)virt_addr); 

    if(argc == 3){
        *((volatile unsigned int *)virt_addr) = writeval_l;
        printf("Written 0x%x\n", writeval_l); 
    }

    read_result = *((volatile unsigned int *)virt_addr);
    printf("Readback 0x%x\n", read_result); 

    fflush(stdout);

    if(munmap((void *)map_base, map_size) == -1) FATAL;
    close(fd);

exit_app:
    printf("ret =%d.\n\n", ret); 

    if(ret < 0){
        printf("\nUsage styntax:\n ./uiomem hex-address [hex-write-value] \
		\nUsage Example, reading FPGA IP version:\n ./uiomem 0xF914000\n\n"); 
    }

    return ret;
}

