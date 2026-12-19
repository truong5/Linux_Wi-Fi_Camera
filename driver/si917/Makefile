obj-m += si917.o

KERNEL_SRC ?= /lib/modules/$(shell uname -r)/build

modules:
	$(MAKE) -C $(KERNEL_SRC) M=$(PWD) modules

dtbo:
	dtc -I dts -O dtb -o si917.dtbo si917.dts

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(PWD) clean
