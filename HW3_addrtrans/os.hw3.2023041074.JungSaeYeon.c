/*
    Operating System Homework #3 - 2-Level Page Table Implementation
    Student: 2023041074 JungSaeYeon

    프로그램 개요
    이 프로그램은 운영체제의 2-level 페이지 테이블 메모리 관리 시스템을 시뮬레이션합니다.
    32비트 가상 주소를 물리 주소로 변환하는 과정을 구현하며,
    가상 주소 공간: 10bit(outer) + 10bit(inner) + 12bit(offset) = 32bit

    주요 기능
    1. 3개 입력 파일(vm.txt, outer_table.txt, inner_table.txt) 파싱
    2. 2-level 페이지 테이블을 통한 가상-물리 주소 매핑
    3. 프로세스별 메모리 사용량 통계 계산 및 출력
*/

#include <stdio.h>      // 표준 입출력 함수 사용 (printf, fopen, fscanf 등)
#include <stdlib.h>     // 동적 메모리 할당 함수 사용 (malloc, free)
#include <string.h>     // 문자열 처리 함수 사용 (strlen)

/*
    VM 엔트리 구조체
    vm.txt 파일의 각 라인을 저장하는 구조체
    프로세스의 가상 메모리 요청 정보를 표현
*/
typedef struct {            
    int pid;                // 프로세스 ID (어떤 프로세스의 요청인지 식별)
    unsigned int cr3;       // 페이지 디렉터리 베이스 레지스터 (CR3 레지스터 값)
    unsigned int vaddr;     // 가상 주소 (변환하고자 하는 32비트 가상 주소)
} vm_entry_t;

/*
    Outer 테이블 엔트리 구조체
    outer_table.txt 파일의 각 라인을 저장하는 구조체
    PGD(Page Global Directory) 역할을 하는 1단계 페이지 테이블 정보
*/
typedef struct {
    int pid;                    // 프로세스 ID (해당 PGD가 속한 프로세스)
    int pgd_index;              // 페이지 디렉터리 인덱스 (가상 주소의 상위 10비트에 해당)
    int valid;                  // 유효성 플래그 (1: 유효한 매핑 존재, 0: 무효)
    unsigned int inner_addr;    // Inner 테이블 주소 (2단계 테이블을 가리키는 포인터)
} outer_entry_t;                

/*
    Inner 테이블 엔트리 구조체
    inner_table.txt 파일의 각 라인을 저장하는 구조체
    PTE(Page Table Entry) 역할을 하는 2단계 페이지 테이블 정보
*/
typedef struct {
    int pid;                    // 프로세스 ID (해당 PTE가 속한 프로세스)
    unsigned int outer_addr;    // 연결된 Outer 테이블 주소 (계층 구조 유지를 위한 참조)
    int inner_index;            // Inner 테이블 인덱스 (가상 주소의 중간 10비트에 해당)
    int valid;                  // 유효성 플래그 (1: 물리 메모리에 실제 할당됨, 0: 미할당)   
    unsigned int pfn;           // 물리 프레임 번호 (Physical Frame Number) - 실제 물리 메모리 위치
} inner_entry_t;

/*
    프로세스별 통계 정보를 저장하는 구조체
    메모리 사용량 계산 및 출력을 위한 통합 데이터 구조
*/
typedef struct {
    int pid;                    // 프로세스 ID
    int vm_request_count;       // VM 요청 수 (총 페이지 수)
    int *pgd_entries;           // 사용된 PGD 인덱스 배열 (동적 할당)
    int pgd_count;              // PGD 엔트리 수
    unsigned int *allocated_pfns; // 할당된 물리 프레임 배열 (동적 할당)
    int pfn_count;              // 할당된 물리 프레임 수
} process_stats_t;

/*
    전역 변수 선언
    파일에서 읽어온 데이터를 저장할 동적 배열들과 크기 정보
*/
vm_entry_t *vm_entries = NULL;          // VM 요청 정보를 저장할 동적 배열
outer_entry_t *outer_entries = NULL;    // Outer 테이블 정보를 저장할 동적 배열
inner_entry_t *inner_entries = NULL;    // Inner 테이블 정보를 저장할 동적 배열

// 각 배열의 원소 개수를 저장하는 변수들
int vm_count = 0;       // vm.txt에서 읽어온 엔트리 개수
int outer_count = 0;    // outer_table.txt에서 읽어온 엔트리 개수  
int inner_count = 0;    // inner_table.txt에서 읽어온 엔트리 개수

/*
    vm.txt 파일을 읽어와서 메모리에 저장하는 함수
    
    파일 형식: pid,0xCR3,0xVADDR
    예시: 100,0x39c,0x12345678
    
    @param filename: 읽어올 파일명 (일반적으로 "vm.txt")
    @return: 성공시 0, 실패시 -1
*/
int load_vm_file(const char *filename) {
    FILE *fp = fopen(filename, "r");        // 파일을 읽기 모드로 열기
    if (!fp) {
        printf("Error: Cannot open %s\n", filename);    // 파일 열기 실패시 에러 메시지
        return -1;
    }   
    
    /*
        1단계: 파일의 전체 라인 수를 세어서 정확한 메모리 크기 계산
        이는 메모리 효율성을 위한 2-pass 파싱 전략
        첫 번째 패스에서 데이터 크기를 파악하고, 두 번째 패스에서 실제 데이터 로드
    */
    char line[256];     // 한 라인을 읽기 위한 임시 버퍼 (충분한 크기로 설정)
    while (fgets(line, sizeof(line), fp)) { // 파일의 끝까지 한 라인씩 읽기
        if (strlen(line) > 1) vm_count++;   // 의미있는 데이터가 있는 라인만 카운트 (빈 줄 제외)
    }
    rewind(fp);     // 파일 포인터를 처음으로 되돌려서 다시 읽을 준비
    
    /*
        2단계: 계산된 라인 수에 맞는 정확한 크기로 메모리 할당
        동적 메모리 할당을 통해 파일 크기에 맞는 메모리만 사용
    */
    vm_entries = (vm_entry_t*)malloc(sizeof(vm_entry_t) * vm_count);    
    if (!vm_entries) {      // 메모리 할당 실패 검사
        printf("Error: Memory allocation failed for VM entries\n");   
        fclose(fp);         // 파일 닫기 (자원 해제)
        return -1;
    }
    
    /*
        3단계: 실제 데이터를 파싱하여 구조체 배열에 저장
        fscanf를 사용하여 형식화된 입력 처리
        CSV 형식에서 16진수를 포함한 데이터 파싱
    */
    for (int i = 0; i < vm_count; i++) {
        // CSV 형식에서 16진수를 포함한 데이터 파싱
        int result = fscanf(fp, "%d,0x%x,0x%x", 
                            &vm_entries[i].pid,     // 프로세스 ID (10진수)
                            &vm_entries[i].cr3,     // CR3 레지스터 값 (16진수)
                            &vm_entries[i].vaddr);  // 가상 주소 (16진수)
        
        if (result != 3) {  // 3개 필드를 모두 성공적으로 읽었는지 검증
            printf("Error: Failed to read vm.txt at line %d (read %d fields)\n", i+1, result);   
            free(vm_entries);   // 할당된 메모리 해제
            vm_entries = NULL;  // 포인터 초기화
            fclose(fp);     // 파일 닫기
            return -1;      // 파싱 실패시 에러 반환
        }
    }
    
    fclose(fp);     // 파일 닫기 (자원 해제)
    printf("Loaded %d VM entries\n", vm_count);    // 성공 메시지 출력
    return 0;       // 성공 반환
}

/*
    outer_table.txt 파일을 읽어와서 메모리에 저장하는 함수
    
    파일 형식: pid,pgd_index,valid,0xinner_addr
    예시: 100,558,1,0x39c
    
    @param filename: 읽어올 파일명 (일반적으로 "outer_table.txt")
    @return: 성공시 0, 실패시 -1
*/
int load_outer_file(const char *filename) {
    FILE *fp = fopen(filename, "r");    // 파일을 읽기 모드로 열기
    if (!fp) {
        printf("Error: Cannot open %s\n", filename);   // 파일 열기 실패시 에러
        return -1;
    }
    
    /*
        1단계: 라인 수 계산 (vm.txt와 동일한 2-pass 전략)
        정확한 메모리 할당을 위한 사전 크기 계산
    */
    char line[256];     // 라인 읽기용 임시 버퍼
    while (fgets(line, sizeof(line), fp)) {
        if (strlen(line) > 1) outer_count++;   // 유효한 라인만 카운트
    }
    rewind(fp);     // 파일 포인터를 처음으로 되돌리기
    
    /*
        2단계: PGD 엔트리를 저장할 메모리 할당
        outer_entry_t 구조체 배열을 동적으로 할당
    */
    outer_entries = (outer_entry_t*)malloc(sizeof(outer_entry_t) * outer_count);
    if (!outer_entries) {   // 메모리 할당 실패 검사
        printf("Error: Memory allocation failed for outer table entries\n");
        fclose(fp);         // 파일 닫기
        return -1;
    }
    
    /*
        3단계: PGD 데이터 파싱 및 저장
        CSV 형식에서 4개 필드를 읽어서 구조체에 저장
    */
    for (int i = 0; i < outer_count; i++) {
        int result = fscanf(fp, "%d,%d,%d,0x%x",
                            &outer_entries[i].pid,         // 프로세스 ID
                            &outer_entries[i].pgd_index,   // PGD 인덱스 (가상 주소 상위 10비트)
                            &outer_entries[i].valid,       // 유효성 플래그
                            &outer_entries[i].inner_addr); // Inner 테이블 주소 (16진수)
        
        if (result != 4) {  // 4개 필드 모두 성공적으로 읽었는지 검증
            printf("Error: Failed to read outer_table.txt at line %d (read %d fields)\n", i+1, result);
            free(outer_entries);   // 할당된 메모리 해제
            outer_entries = NULL;   // 포인터 초기화
            fclose(fp);
            return -1;
        }
    }
    
    fclose(fp);     // 파일 닫기
    printf("Loaded %d outer table entries\n", outer_count);    // 성공 메시지
    return 0;
}

/*
    inner_table.txt 파일을 읽어와서 메모리에 저장하는 함수

    파일 형식: pid,0xouter_addr,inner_index,valid,0xpfn
    예시: 100,0x39c,688,1,0xa4080c

    @param filename: 읽어올 파일명 (일반적으로 "inner_table.txt")
    @return: 성공시 0, 실패시 -1
*/
int load_inner_file(const char *filename) {
    FILE *fp = fopen(filename, "r");    // 파일을 읽기 모드로 열기
    if (!fp) {
        printf("Error: Cannot open %s\n", filename);
        return -1;
    }
    
    /*
        1단계: 라인 수 계산
        PTE 엔트리 개수를 파악하여 적절한 메모리 크기 계산
    */
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        if (strlen(line) > 1) inner_count++;   // 유효한 라인만 카운트
    }
    rewind(fp);     // 파일 포인터 초기화
    
    /*
        2단계: PTE 엔트리를 저장할 메모리 할당
        inner_entry_t 구조체 배열을 동적으로 할당
    */
    inner_entries = (inner_entry_t*)malloc(sizeof(inner_entry_t) * inner_count);
    if (!inner_entries) {   // 메모리 할당 실패 검사
        printf("Error: Memory allocation failed for inner table entries\n");
        fclose(fp);
        return -1;
    }
    
    /*
        3단계: PTE 데이터 파싱 및 저장
        CSV 형식에서 5개 필드를 읽어서 구조체에 저장
    */
    for (int i = 0; i < inner_count; i++) {
        int result = fscanf(fp, "%d,0x%x,%d,%d,0x%x",
                            &inner_entries[i].pid,         // 프로세스 ID
                            &inner_entries[i].outer_addr,  // 연결된 Outer 테이블 주소 (16진수)
                            &inner_entries[i].inner_index, // Inner 테이블 인덱스 (가상 주소 중간 10비트)
                            &inner_entries[i].valid,       // 유효성 플래그 (물리 메모리 할당 여부)
                            &inner_entries[i].pfn);        // 물리 프레임 번호 (16진수)
        
        if (result != 5) {  // 5개 필드 모두 성공적으로 읽었는지 검증
            printf("Error: Failed to read inner_table.txt at line %d (read %d fields)\n", i+1, result);
            free(inner_entries);   // 할당된 메모리 해제
            inner_entries = NULL;   // 포인터 초기화
            fclose(fp);
            return -1;
        }
    }
    
    fclose(fp);     // 파일 닫기
    printf("Loaded %d inner table entries\n", inner_count);    // 성공 메시지
    return 0;
}

/*
    32비트 가상 주소를 3개 구성요소로 분할하는 함수

    2-level 페이지 테이블의 핵심 - 가상 주소 해석
    32비트 = [31-22: Outer Index] [21-12: Inner Index] [11-0: Offset]

    @param vaddr: 분할할 32비트 가상 주소
    @param outer: 상위 10비트 (Outer 테이블 인덱스) 저장 포인터
    @param inner: 중간 10비트 (Inner 테이블 인덱스) 저장 포인터  
    @param offset: 하위 12비트 (페이지 내 오프셋) 저장 포인터
*/
void parse_vaddr(unsigned int vaddr, unsigned int *outer, unsigned int *inner, unsigned int *offset) {
    /*
        비트 마스킹을 통한 가상 주소 분할
    
        1. 페이지 내 오프셋 추출 (하위 12비트)
            0xFFF = 111111111111 (12개의 1비트)
            4KB 페이지 크기에서 페이지 내 위치를 나타냄 (0~4095)
    */
    *offset = vaddr & 0xFFF;                // 하위 12bit: 페이지 내 오프셋
    
    /*
        2. Inner 테이블 인덱스 추출 (중간 10비트)
            12비트 오른쪽 시프트로 오프셋 제거 후
            0x3FF = 1111111111 (10개의 1비트)로 마스킹
            Inner 테이블에서의 인덱스를 나타냄 (0~1023)
    */
    *inner = (vaddr >> 12) & 0x3FF;         // 중간 10bit: Inner 테이블 인덱스
    
    /*
        3. Outer 테이블 인덱스 추출 (상위 10비트)
            22비트 오른쪽 시프트로 오프셋과 Inner 인덱스 제거 후
            0x3FF로 마스킹하여 상위 10비트만 추출
            Outer 테이블(PGD)에서의 인덱스를 나타냄 (0~1023)
    */
    *outer = (vaddr >> 22) & 0x3FF;         // 상위 10bit: Outer 테이블 인덱스
}

/*
    정수 배열에 중복 없이 값을 추가하는 함수

    선형 검색을 통해 중복을 확인하고, 중복이 아닌 경우에만 추가
    프로세스별 고유한 PGD 엔트리 개수를 정확히 계산하기 위해 사용

    @param array: 값을 저장할 배열
    @param count: 현재 배열에 저장된 원소 개수
    @param value: 추가하려는 값
    @return: 업데이트된 원소 개수
 */
int add_unique(int *array, int count, int value) {
    // 기존 배열에서 동일한 값이 있는지 선형 검색 (O(n) 시간복잡도)
    for (int i = 0; i < count; i++) {
        if (array[i] == value) return count;    // 중복 발견시 추가하지 않고 기존 count 반환
    }
    
    // 중복이 아닌 경우 배열 끝에 새 값 추가
    array[count] = value;
    return count + 1;       // 증가된 count 반환
}

/*
    unsigned int 배열에 중복 없이 값을 추가하는 함수

    add_unique 함수의 unsigned int 버전
    물리 프레임 번호(PFN)의 중복을 제거하기 위해 사용

    @param array: 값을 저장할 배열 (unsigned int 타입)
    @param count: 현재 배열에 저장된 원소 개수
    @param value: 추가하려는 값 (unsigned int 타입)
    @return: 업데이트된 원소 개수
*/
int add_unique_pfn(unsigned int *array, int count, unsigned int value) {
    // 기존 배열에서 동일한 값이 있는지 선형 검색 (O(n) 시간복잡도)
    for (int i = 0; i < count; i++) {
        if (array[i] == value) return count;    // 중복 발견시 기존 count 반환
    }
    
    // 중복이 아닌 경우 배열 끝에 새 값 추가
    array[count] = value;
    return count + 1;       // 증가된 count 반환
}

/*
    특정 가상 주소에 대해 2-level 페이지 테이블 워킹을 수행하는 함수
    
    실제 MMU(Memory Management Unit)의 동작을 시뮬레이션하여
    가상 주소를 물리 주소로 변환하는 과정을 구현
    
    @param pid: 프로세스 ID
    @param vaddr: 변환할 가상 주소
    @param stats: 프로세스 통계 정보를 저장할 구조체 포인터
    @return: 성공시 물리 주소, 실패시 0
*/
unsigned int translate_address(int pid, unsigned int vaddr, process_stats_t *stats) {
    // 1단계: 가상 주소 파싱 (32bit -> 10bit + 10bit + 12bit)
    unsigned int outer_idx, inner_idx, offset;
    parse_vaddr(vaddr, &outer_idx, &inner_idx, &offset);
    
    // 2단계: Outer Table (PGD) 검색
    unsigned int inner_table_addr = 0;  // Inner 테이블 주소를 저장할 변수
    int found_outer = 0;                // PGD 엔트리 발견 여부 플래그
    
    /*
        PGD에서 outer_idx에 해당하는 엔트리를 찾기
        실제 MMU에서는 CR3 + outer_idx * sizeof(entry)로 직접 접근하지만,
        시뮬레이션에서는 순차 검색으로 해당 엔트리 찾기
    */
    for (int i = 0; i < outer_count; i++) {
        if (outer_entries[i].pid == pid && 
            outer_entries[i].pgd_index == (int)outer_idx && 
            outer_entries[i].valid == 1) {
            
            inner_table_addr = outer_entries[i].inner_addr;    // Inner 테이블 주소 획득
            found_outer = 1;    // PGD 엔트리 발견 표시
            
            // 통계 정보 업데이트: 고유한 PGD 인덱스 추가
            stats->pgd_count = add_unique(stats->pgd_entries, stats->pgd_count, outer_entries[i].pgd_index);
            break;  // 해당 엔트리를 찾았으므로 루프 종료
        }
    }
    
    // PGD에서 해당 엔트리를 찾지 못한 경우 (페이지 폴트 상황)
    if (!found_outer) {
        return 0;   // 변환 실패 (실제 시스템에서는 페이지 폴트 발생)
    }
    
    // 3단계: Inner Table (PTE) 검색
    /*
        Inner 테이블에서 inner_idx에 해당하는 PTE를 찾기
        찾은 Inner 테이블 주소와 inner_idx를 이용하여 실제 물리 프레임 찾기
    */
    for (int i = 0; i < inner_count; i++) {
        if (inner_entries[i].pid == pid &&
            inner_entries[i].outer_addr == inner_table_addr &&
            inner_entries[i].inner_index == (int)inner_idx &&
            inner_entries[i].valid == 1) {
            
            // 통계 정보 업데이트: 할당된 물리 프레임 추가
            stats->pfn_count = add_unique_pfn(stats->allocated_pfns, stats->pfn_count, inner_entries[i].pfn);
            
            // 물리 주소 계산: PFN(Physical Frame Number) + offset
            // 최종 물리 주소 = (PFN << 12) + offset (페이지 크기 4KB = 2^12)
            return (inner_entries[i].pfn << 12) + offset;
        }
    }
    
    // Inner 테이블에서도 해당 엔트리를 찾지 못한 경우
    return 0;   // 변환 실패
}

/*
    프로세스별 통계 구조체를 초기화하는 함수
    
    동적 메모리 할당을 통해 각 프로세스의 통계 정보를 저장할 공간 준비
    
    @param stats: 초기화할 통계 구조체 포인터
    @param pid: 프로세스 ID
    @param max_entries: 예상되는 최대 엔트리 수 (메모리 할당 크기 결정)
    @return: 성공시 0, 실패시 -1
*/
int init_process_stats(process_stats_t *stats, int pid, int max_entries) {
    stats->pid = pid;                   // 프로세스 ID 설정
    stats->vm_request_count = 0;        // VM 요청 수 초기화
    stats->pgd_count = 0;               // PGD 엔트리 수 초기화
    stats->pfn_count = 0;               // 물리 프레임 수 초기화
    
    // PGD 엔트리 배열 동적 할당 (최대 1024개의 PGD 인덱스 가능)
    stats->pgd_entries = (int*)malloc(sizeof(int) * max_entries);
    if (!stats->pgd_entries) {
        printf("Error: Memory allocation failed for PGD entries\n");
        return -1;
    }
    
    // 물리 프레임 배열 동적 할당
    stats->allocated_pfns = (unsigned int*)malloc(sizeof(unsigned int) * max_entries);
    if (!stats->allocated_pfns) {
        printf("Error: Memory allocation failed for PFN entries\n");
        free(stats->pgd_entries);   // 이전에 할당된 메모리 해제
        return -1;
    }
    
    return 0;   // 초기화 성공
}

/*
    프로세스별 통계 구조체의 메모리를 해제하는 함수
    
    @param stats: 해제할 통계 구조체 포인터
*/
void cleanup_process_stats(process_stats_t *stats) {
    if (stats->pgd_entries) {       // PGD 엔트리 배열 해제
        free(stats->pgd_entries);
        stats->pgd_entries = NULL;
    }
    if (stats->allocated_pfns) {    // 물리 프레임 배열 해제
        free(stats->allocated_pfns);
        stats->allocated_pfns = NULL;
    }
}

/*
    프로세스별 통계 정보를 result.txt와 동일한 형식으로 출력하는 함수
    
    @param stats: 출력할 프로세스 통계 정보
*/
void print_process_stats(const process_stats_t *stats) {
    // 프로세스 기본 정보: PID, 총 메모리 크기, 요청 페이지 수
    // 주의: "memory size : " 다음에 공백이 하나 더 있음
    printf("Process : %d, memory size : %d,  requires %d pages\n",
            stats->pid,                          // 프로세스 ID
            stats->vm_request_count * 4096,      // 총 가상 메모리 크기 (페이지당 4KB)
            stats->vm_request_count);            // 요청된 총 페이지 수
    
    // PGD 엔트리 개수 출력
    printf("#PGD entry : %d\n", stats->pgd_count);
        
    /*
        PGD entries 배열 형태로 출력
        형식: [entry1, entry2, entry3, ...]
        주의: 공백 형식을 result.txt와 정확히 일치시킴
    */
    printf("PGD entries : [");
    for (int i = 0; i < stats->pgd_count; i++) {
        printf("%d", stats->pgd_entries[i]);           // PGD 인덱스 출력
        if (i < stats->pgd_count - 1) printf(", ");    // 마지막 원소가 아니면 쉼표와 공백
    }
    printf("]\n");
    
    /*
        할당된 물리 페이지 주소들을 16진수 형태로 출력
        형식: ['0x주소1', '0x주소2', '0x주소3', ...]
        주의: 작은따옴표와 16진수 형식을 정확히 맞춤
    */
    printf("Process %d allocated pages : [", stats->pid);
    for (int i = 0; i < stats->pfn_count; i++) {
        printf("'0x%x'", stats->allocated_pfns[i]);    // 작은따옴표 + 16진수
        if (i < stats->pfn_count - 1) printf(", ");    // 마지막 원소가 아니면 쉼표와 공백
    }
    printf("]\n");
    
    /*
        통계 정보 출력
        - TOTAL PTEntry: 총 페이지 테이블 엔트리 수
        - TOTAL valid: 실제로 할당된 유효한 페이지 수
        주의: 마지막에 빈 줄 추가
    */
    printf("TOTAL PTEntry : %d TOTAL valid : %d\n\n",
            stats->vm_request_count, stats->pfn_count);
}

/*
    2-level 페이지 테이블 매핑을 처리하고 결과를 출력하는 핵심 함수

    이 함수는 운영체제의 MMU(Memory Management Unit) 동작을 시뮬레이션하며
    다음과 같은 과정을 수행합니다
        1. 프로세스별로 VM 요청을 그룹화
        2. 각 가상 주소에 대해 실제 2-level 페이지 테이블 워킹 수행
        3. 프로세스별 메모리 사용량 통계 계산
        4. result.txt와 동일한 형식으로 결과 출력
*/
void process_page_mapping() {
    int current_pid = -1;                    // 현재 처리 중인 프로세스 ID (-1: 초기값)
    process_stats_t current_stats;           // 현재 프로세스의 통계 정보
    int stats_initialized = 0;              // 통계 구조체 초기화 여부 플래그
    
    /*
        메인 처리 루프: VM 엔트리를 순차적으로 처리
        i <= vm_count로 설정하여 마지막 프로세스도 처리할 수 있도록 함
    */
    for (int i = 0; i <= vm_count; i++) {
        /*
            프로세스 경계 감지 조건
            1. 모든 엔트리 처리 완료 (i == vm_count)
            2. 새로운 프로세스 시작 (PID 변경)
         */
        if (i == vm_count || (current_pid != vm_entries[i].pid)) {
            
            /*
                이전 프로세스의 처리 결과 출력
                (첫 번째 iteration이 아닌 경우에만)
            */
            if (current_pid != -1 && stats_initialized) {
                print_process_stats(&current_stats);   // result.txt 형식으로 출력
                cleanup_process_stats(&current_stats); // 메모리 해제
                stats_initialized = 0;                 // 초기화 플래그 리셋
            }
            
            // 모든 엔트리 처리 완료시 루프 종료
            if (i == vm_count) break;
            
            /*
                새 프로세스 처리를 위한 상태 초기화
                다음 프로세스의 통계를 새로 시작하기 위해 설정
            */
            current_pid = vm_entries[i].pid;    // 새 프로세스 ID로 업데이트
            
            // 새 프로세스의 통계 구조체 초기화 (충분한 크기로 할당)
            if (init_process_stats(&current_stats, current_pid, 1000) == 0) {
                stats_initialized = 1;  // 초기화 성공 표시
            } else {
                printf("Error: Failed to initialize stats for process %d\n", current_pid);
                continue;   // 초기화 실패시 해당 프로세스 건너뛰기
            }
        }
        
        // 통계 구조체가 제대로 초기화되지 않은 경우 건너뛰기
        if (!stats_initialized) continue;
        
        // 현재 프로세스의 VM 요청 수 증가
        current_stats.vm_request_count++;
        
        /*
            핵심: 실제 2-Level 페이지 테이블 워킹 수행
            
            각 가상 주소에 대해 MMU의 주소 변환 과정을 시뮬레이션
            1. 가상 주소 파싱 (32bit -> 10+10+12 bit)
            2. PGD 테이블에서 해당 엔트리 검색
            3. Inner 테이블에서 최종 물리 프레임 검색
            4. 통계 정보 업데이트 (중복 제거 포함)
        */
        unsigned int physical_addr = translate_address(current_pid, vm_entries[i].vaddr, &current_stats);
        
        // 주소 변환 결과 확인 (디버깅 목적, 실제 출력에는 포함되지 않음)
        if (physical_addr == 0) {
            // 페이지 폴트 상황 (실제 시스템에서는 스왑이나 요청 페이징 처리)
            // 시뮬레이션에서는 단순히 변환 실패로 처리
        }
    }
}

/*
    전역 메모리 정리 함수
    
    프로그램 종료 시 할당된 모든 동적 메모리를 해제하여
    메모리 누수를 방지합니다.
*/
void cleanup() {
    if (vm_entries) {           // VM 엔트리 배열 해제
        free(vm_entries);
        vm_entries = NULL;      // 댕글링 포인터 방지
    }
    if (outer_entries) {        // Outer 테이블 엔트리 배열 해제
        free(outer_entries);
        outer_entries = NULL;
    }
    if (inner_entries) {        // Inner 테이블 엔트리 배열 해제
        free(inner_entries);
        inner_entries = NULL;
    }
}

/*
    메인 함수
    
    프로그램의 진입점으로서 전체 실행 흐름을 제어합니다
    1. 입력 파일들을 순차적으로 로드
    2. 2-level 페이지 테이블 매핑 처리
    3. 메모리 정리 및 프로그램 종료
    
    @return: 성공시 0, 실패시 -1
*/
int main() {
    printf("=== 2-Level Page Table Mapper ===\n");
    printf("Student: 2023041074 JungSaeYeon\n\n");
    
    /*
        단계 1: VM 요청 파일 로드
        각 프로세스의 가상 메모리 요청 정보를 메모리에 로드
    */
    if (load_vm_file("vm.txt") != 0) {
        printf("Failed to load vm.txt\n");
        return -1;  // 파일 로드 실패시 프로그램 종료
    }
    
    /*
        단계 2: Outer 테이블 (PGD) 파일 로드
        1단계 페이지 테이블 정보를 메모리에 로드
    */
    if (load_outer_file("outer_table.txt") != 0) {
        printf("Failed to load outer_table.txt\n");
        cleanup();  // 이미 할당된 메모리 정리
        return -1;
    }
    
    /*
        단계 3: Inner 테이블 (PTE) 파일 로드
        2단계 페이지 테이블 정보를 메모리에 로드
    */
    if (load_inner_file("inner_table.txt") != 0) {
        printf("Failed to load inner_table.txt\n");
        cleanup();  // 이미 할당된 메모리 정리
        return -1;
    }
    
    /*
        단계 4: 2-level 페이지 테이블 매핑 처리
        로드된 데이터를 바탕으로 실제 주소 변환 시뮬레이션 수행
    */
    process_page_mapping();
    
    /*
        단계 5: 자원 정리 및 프로그램 종료
        모든 동적 할당된 메모리를 해제하여 깔끔한 종료
    */
    cleanup();
    
    printf("=== Program completed successfully ===\n");
    return 0;   // 성공적인 프로그램 종료
}