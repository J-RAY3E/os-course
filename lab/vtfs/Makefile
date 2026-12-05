obj-m += source/vtfs.o

source/vtfs-objs := source/vtfs_main.o \
                    source/http.o \
                    source/vtfs_inode.o \
                    source/vtfs_dir.o \
                    source/vtfs_file.o \
                    source/vtfs_super.o

PWD := $(CURDIR)
KDIR = /lib/modules/`uname -r`/build
EXTRA_CFLAGS = -Wall -g

all:
	make -C $(KDIR) M=$(PWD) modules

clean:
	make -C $(KDIR) M=$(PWD) clean
	rm -rf .cache
