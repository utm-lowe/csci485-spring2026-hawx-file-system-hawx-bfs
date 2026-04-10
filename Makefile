all: utils/mkdisk utils/bfs

# test the filesystem
fstest: utils/mkdisk utils/bfs
	utils/fstest.sh

utils/mkdisk: utils/mkdisk.c
	gcc -Wall -o utils/mkdisk utils/mkdisk.c

utils/bfs: utils/bfs.o utils/fs.o 
	gcc -g -Wall -o utils/bfs utils/bfs.o utils/fs.o

utils/fs.o: fs/fs.c fs/fs.h fs/fstypes.h
	gcc -g -Ifs -Iutils -Wall -o utils/fs.o -c fs/fs.c

utils/bfs.o: utils/bfs.c fs/fs.h
	gcc -Ifs -Iutils -Wall -o utils/bfs.o -c utils/bfs.c

# Prevent deletion of intermediate files, e.g. cat.o, after first build, so
# that disk image changes after first build are persistent until clean.  More
# details:
# http://www.gnu.org/software/make/manual/html_node/Chained-Rules.html
.PRECIOUS: %.o

clean: 
	rm -f *.tex *.dvi *.idx *.aux *.log *.ind *.ilg \
	*/*.o */*.d */*.asm */*.sym $K/libprecompiled-* \
	$U/init $K/kernel disk.img \
	utils/mkdisk utils/bfs .gdbinit \
	$U/bin-* userlib/*.a 