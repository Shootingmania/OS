#invoke make inside following directories and in this order: loader, launch, fib
#move the lib_simpleloader.so and launch binaries inside bin directory
#Provide the command for cleanup
default:
	mkdir -p bin
	cd loader && make
	cd launcher && make
	cd test && make
	mv loader/lib_simpleloader.so bin/
	mv launcher/launch bin/
clean:
	cd loader && make clean
	cd launcher && make clean
	cd test && make clean
	rm -rf bin