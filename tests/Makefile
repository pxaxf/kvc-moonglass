all: codec_test viewer_test
codec_test: codec_test.c ../common/strip_enc.c ../common/strip_dec.c ; $(CC) -O2 -Wall -Wno-parentheses $^ -lm -o $@
strip_dec.o: ../common/strip_dec.c ; $(CC) -O2 -c $< -o $@
viewer_test: viewer_test.cpp ../pc/client.cpp strip_dec.o ; $(CXX) -std=c++17 -O2 $^ -lpthread -o $@
clean: ; rm -f codec_test viewer_test strip_dec.o
