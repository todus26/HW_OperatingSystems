# 눈치 게임 Makefile

# 컴파일러 및 플래그 설정
CC = gcc
CFLAGS = -Wall -Wextra -O2 -pthread
DEBUG_FLAGS = -g -DDEBUG

# 타겟 이름 설정
TARGET = os.hw2.2023041074.SaeYeonJung
SRC = os.hw2.2023041074.SaeYeonJung.c

# 기본 타겟
all: $(TARGET)

# 실행 파일 빌드
$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

# 디버그 모드로 빌드
debug: CFLAGS += $(DEBUG_FLAGS)
debug: $(TARGET)

# 실행 - 10개 스레드로 테스트
run: $(TARGET)
	./$(TARGET) 10

# 실행 - 사용자 지정 스레드 수로 테스트
run_with: $(TARGET)
	./$(TARGET) $(THREADS)

# 타겟 및 오브젝트 파일 삭제
clean:
	rm -f $(TARGET) *.o

# .PHONY 타겟 지정 (파일이 아닌 타겟)
.PHONY: all debug run run_with test_large clean