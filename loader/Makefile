#Create lib_simpleloader.so from loader.c

all:
	mkdir -p ../bin
	gcc -m32 -shared -fPIC -o ../bin/lib_simpleloader.so loader.c
#Provide the command for cleanup
clean:
	-@rm -f ../bin/lib_simpleloader.so
