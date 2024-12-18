# uiomem and library

A simple tool to do safe access to HW registers in place of `devmem2`.
This package provides both a library to use in other applications and a 
command-line tool to access 32-bit registers.

The generic kernel driver this tool leverages supports interrupts as well but
this tool doesn't support it at this point.

## Requirements

Before this tool can be used, the following requirements must be fulfilled:

* The device-tree on the platform must contain a UIO device node
* The UIO subsystem must be enabled in your kernel.
* The kernel commandline must define a compatible string for the generic module.

### Device-tree example

```dts
uio_ddr_ram@0x20000000 {
	compatible = "generic-uio";
	reg = <0x20000000 0x10000000>;
	/*interrupts = <0 29 4>;*/
};
```

The interrupts are optional and not currently supported.

### Kernel configuration option

```
CONFIG_UIO=y
UIO_PDRV_GENIRQ=y
```

### Kernel commandline param

The following must be appended to the kernel's commandline.

```commandline
uio_pdrv_genirq.of_id=generic-uio
```

## Binary example

The binary can, aside reading and writing addresses, do the following:

* Print a list of UIO devices
* Reduce print to only read or readback value
* Print a range of registers
* From a name, obtain the index for the related UIO device

### Read example

(form 1) The format is: `uiomem <address>`

```commandline
root@samana-on-styx:~# uiomem 0x20000000 
from addr: 0x0 (finite addr: 0x20000000)        read: 0x12345678
```

(form 2) The format is: `uiomem <uio> <map> <address>`

```commandline
root@samana-on-styx:~# uiomem 1 0 0x0 
from addr: 0x0 (finite addr: 0x20000000)        read: 0x12345678
```

### Read range example

(form 1)
```commandline
uiomem -r 0x40 0x20000000
addr 0x0000: 0x00000021 0x00000022 0x00000023 0x00000024
addr 0x0010: 0x00000002 0x00000000 0x00000000 0x00000000
addr 0x0020: 0x00000003 0x00000000 0x00000000 0x00000000
addr 0x0030: 0x00000004 0x00000000 0x00000000 0x00000000
```

(form 2)
```commandline
uiomem -r 0x40 1 0 0x0
addr 0x0000: 0x00000021 0x00000022 0x00000023 0x00000024
addr 0x0010: 0x00000002 0x00000000 0x00000000 0x00000000
addr 0x0020: 0x00000003 0x00000000 0x00000000 0x00000000
addr 0x0030: 0x00000004 0x00000000 0x00000000 0x00000000
```

### Write example

The format is: `uiomem <uio> <map> <offset> <value>`

```commandline
root@samana-on-styx:~# uiomem 1 0 0x0 0x12345678
to addr: 0x0 (finite addr: 0x20000000)  write: 0x12345678
readback from addr: 0x0 (finite addr: 0x20000000)       read: 0x12345678
```

### Example of listing UIO devices

```commandline
root@samana-on-styx:~# uiomem -l
Accessible UIO devices:
        uio0: name: uio_lw_h2f
                map0 name: uio_lw_h2f@0xF9000000
                map0 addr: 0xf9000000
                map0 size: 0x200000
                map0 offs: 0x0
        uio1: name: uio_ddr_ram
                map0 name: uio_ddr_ram@0x20000000
                map0 addr: 0x20000000
                map0 size: 0x10000000
                map0 offs: 0x0
        uio2: name: uio_eth_block
                map0 name: uio_eth_block@0x90000000
                map0 addr: 0x90000000
                map0 size: 0xb0000
                map0 offs: 0x0
        uio3: name: uio_ethernet_debug
                map0 name: uio_ethernet_debug@90000060
                map0 addr: 0x90000000
                map0 size: 0x1000
                map0 offs: 0x60
```

## Library example

The following functions can be used as examples to get the sense of how to use
the library:

In library:
* `uio_read()`
* `uio_write()`

# Tests
After building, run the tests by executing the following command:

```commandline
ctest <build-dir>/tests
```

## Failed test reproduction
Some tests have randomised inputs using a seed. To reproduce a test with a given seed, run the following command:

```commandline
<build-dir>/tests/unittests/tests --rng-seed <seed> 
``` 
