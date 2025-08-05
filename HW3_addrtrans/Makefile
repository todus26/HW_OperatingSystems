
# 컴파일러 및 플래그 설정
CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2
DEBUG_FLAGS = -g -DDEBUG

STUDENT_ID = 2023041074
STUDENT_NAME = JungSaeYeon

# 파일 이름 설정
TARGET = os.hw3.$(STUDENT_ID).$(STUDENT_NAME)
SRC = os.hw3.$(STUDENT_ID).$(STUDENT_NAME).c
HEADER = os.hw3.$(STUDENT_ID).$(STUDENT_NAME).h

# 입력 파일들
INPUT_FILES = vm.txt outer_table.txt inner_table.txt result.txt

# 기본 타겟
all: $(TARGET)

# 실행 파일 빌드
$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

# 디버그 모드로 빌드
debug: CFLAGS += $(DEBUG_FLAGS)
debug: $(TARGET)

# 실행
run: $(TARGET)
	./$(TARGET)

# 결과 비교
compare: $(TARGET)
	@echo "Running page table mapper and comparing results..."
	./$(TARGET) > output.txt
	@if [ -f result.txt ]; then \
		echo "Comparing with expected result..."; \
		diff output.txt result.txt; \
		if [ $$? -eq 0 ]; then \
			echo "✓ Output matches expected result!"; \
		else \
			echo "✗ Output differs from expected result"; \
		fi; \
	else \
		echo "result.txt not found for comparison"; \
	fi

# 필요한 파일들 확인
check:
	@echo "Checking required files..."
	@for file in $(INPUT_FILES); do \
		if [ -f $$file ]; then \
			echo "✓ $$file found"; \
		else \
			echo "✗ $$file missing"; \
		fi; \
	done
	@if [ -f $(SRC) ]; then echo "✓ Source file found"; else echo "✗ Source file missing"; fi
	@if [ -f Makefile ]; then echo "✓ Makefile found"; else echo "✗ Makefile missing"; fi

# 메모리 검사 (valgrind 필요)
memcheck: $(TARGET)
	@if command -v valgrind >/dev/null 2>&1; then \
		echo "Running memory leak check..."; \
		valgrind --leak-check=full --show-leak-kinds=all ./$(TARGET); \
	else \
		echo "valgrind not found. Install with: sudo apt install valgrind"; \
	fi

package:
	@echo "Creating submission package..."
	@mkdir -p submission
	@cp $(SRC) submission/
	@if [ -f $(HEADER) ]; then cp $(HEADER) submission/; fi
	@cp Makefile submission/
	@cp $(INPUT_FILES) submission/
	@cp os.hw3.$(STUDENT_ID).$(STUDENT_NAME).pdf submission/ 2>/dev/null || echo "⚠ PDF file not found"
	@cd submission && zip -r ../os.hw3.$(STUDENT_ID).$(STUDENT_NAME).zip .
	@rm -rf submission
	@echo "✓ Package created: os.hw3.$(STUDENT_ID).$(STUDENT_NAME).zip"

# 정리
clean:
	rm -f $(TARGET) *.o output.txt core

# 전체 정리 (패키지 파일까지)
distclean: clean
	rm -f *.zip

help:
	@echo "Available targets:"
	@echo "  all      - Build the executable (default)"
	@echo "  run      - Build and run the program"
	@echo "  compare  - Run and compare output with result.txt"
	@echo "  check    - Check if all required files exist"
	@echo "  debug    - Build with debug flags"
	@echo "  memcheck - Run memory leak detection"
	@echo "  package  - Create submission zip file"
	@echo "  clean    - Remove build files"
	@echo "  distclean- Remove all generated files"
	@echo "  help     - Show this help"

# .PHONY 타겟 지정 (파일이 아닌 타겟)
.PHONY: all debug run compare check memcheck package clean distclean help