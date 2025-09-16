#!/bin/bash

dd if=/dev/zero of=myfs.img bs=1M count=1000
sudo sysctl vm.nr_hugepages=1

cat /proc/meminfo | grep HugePages

gcc -o myfs myfs.c
./myfs
