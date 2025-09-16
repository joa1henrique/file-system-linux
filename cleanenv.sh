#!/bin/bash

sudo sysctl vm.nr_hugepages=0
rm -rf myfs
rm myfs.img
