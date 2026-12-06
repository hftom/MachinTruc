# the bench of the stabilization: make, then see README.md
V = ../../core/vidstab
CSRC = $(V)/boxblur.c $(V)/frameinfo.c $(V)/vidstab.c $(V)/localmotion2transform.c $(V)/motiondetect.c \
	$(V)/motiondetect_opt.c $(V)/serialize.c $(V)/transform.c $(V)/transformfixedpoint.c $(V)/transformtype.c $(V)/vsvector.c

all: gen vsrun vsrun2 warp

gen: gen.cpp common.h
	g++ -O2 -o $@ gen.cpp

vsrun: vsrun.cpp $(CSRC)
	mkdir -p obj && gcc -O3 -fopenmp -w -c $(CSRC) -I$(V) && mv *.o obj/
	g++ -O3 -fopenmp -w -I$(V) -o $@ vsrun.cpp obj/*.o -lm

vsrun2: vsrun2.cpp vsrun
	g++ -O3 -fopenmp -w -I$(V) -o $@ vsrun2.cpp obj/*.o -lm

warp: warp.cpp
	g++ -O3 -fopenmp -o $@ warp.cpp

clean:
	rm -rf gen vsrun vsrun2 warp obj work
