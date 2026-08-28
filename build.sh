#!/bin/bash
echo "\n\n------------------"
echo "Starting the build"
echo "------------------\n"

make clean
make project

echo "\n\n------------------------------------------------------------"
echo "Build finished. Starting the program with default parameters"
echo "------------------------------------------------------------\n"

./project test/requests.csv

echo "\n\n-----------------"
echo "Programm is done."
echo "-----------------"

exit 1