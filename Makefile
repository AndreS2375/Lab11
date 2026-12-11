
obj-m += iot_sensor.o

KDIR := /lib/modules/$(shell uname -r)/build

PWD := $(shell pwd)

.PHONY: all clean dashboard

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

dashboard:
	$(CC) -Wall -Wextra -O2 -o dashboard dashboard.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	$(RM) dashboard
