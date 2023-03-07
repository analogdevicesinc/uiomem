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
#define VERSION "0.5"
#define UIO0_BASE      0xF9000000UL
#define UIO1_BASE      0x20000000UL
#define UIO2_BASE      0x90000000UL
#define UIO0_SIZE      0x200000UL
#define UIO1_SIZE      0x10000000UL
#define UIO2_SIZE      0x20000UL
#define UIO0_DRIVER    "/dev/uio0" /*base is 0xF9000000*/
#define UIO1_DRIVER    "/dev/uio1" /*base is 0x20000000*/
#define UIO2_DRIVER    "/dev/uio2" /*base is 0x90000000*/
#define ADI_CHAR_ARRAY_MAX 256U

int main(int argc, char **argv) {
    int fd,ret = 0;
    volatile void *map_base, *virt_addr; 
    unsigned int read_result, writeval_l;
    unsigned long int target = 0;
    unsigned long int map_mask = 0;
    unsigned long int map_size = 0;
    char driver[ADI_CHAR_ARRAY_MAX + 1] = {'\0'};

    printf("\nuiomem version %s\n",VERSION); 

    if(argc != 2 && argc != 3)
    {
        printf("Error: uiomem needs 1(rd) or 2(wr) arguments.\n"); 
        ret= -1; goto exit_app;
    }

    target = strtoul(argv[1], NULL, 16);
    if(target >= UIO0_BASE && target < UIO0_BASE + UIO0_SIZE)
    {
        strncpy(driver,UIO0_DRIVER,ADI_CHAR_ARRAY_MAX);
        map_size = UIO0_SIZE;
    }
    else if(target >= UIO1_BASE && target < UIO1_BASE + UIO1_SIZE)
    {
        strncpy(driver,UIO1_DRIVER,ADI_CHAR_ARRAY_MAX);
        map_size = UIO1_SIZE;
    }
    else if(target >= UIO2_BASE && target < UIO2_BASE + UIO2_SIZE)
    {
        strncpy(driver,UIO2_DRIVER,ADI_CHAR_ARRAY_MAX);
        map_size = UIO2_SIZE;
    }
    else{
        printf("Error: address 0x%lx is out of range.\n",target); 
        ret= -2; goto exit_app;
    }

    if(target % 4 != 0)
    {
        printf("Error: address 0x%lx must be u32(4 bytes) aligned.\n",target); 
        ret= -3; goto exit_app;
    }
	
    map_mask = map_size - 1;
    printf("driver is: %s, accessing target reg = 0x%lx .\n",driver,target); 

    if(strcmp(driver,UIO0_DRIVER) != 0 && strcmp(driver,UIO1_DRIVER) != 0
       && strcmp(driver,UIO2_DRIVER) != 0){
        printf("Error: This driver %s is not supported.\n",driver); 
        ret= -4; goto exit_app;
    }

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

exit_app:
    printf("ret =%d.\n\n", ret); 

    if(ret < 0){
        printf("\nUsage styntax:\n ./uiomem hex-address [hex-write-value] \
		\nUsage Example, reading FPGA IP version:\n ./uiomem 0xF914000\n\n"); 
    }

    if(munmap((void *)map_base, map_size) == -1) FATAL;
    close(fd);
    return ret;
}

