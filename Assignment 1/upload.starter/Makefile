#invoke make inside following directories and in this order: loader, launch, fib
#move the lib_simpleloader.so and launch binaries inside bin directory
#Provide the command for cleanup
.PHONY: default clean
default:
	mkdir -p bin
	cd loader && make
	cd launcher && make
	cd test && make
clean:
	cd loader && make clean
	cd launcher && make clean
	cd test && make clean
	rm -rf bin