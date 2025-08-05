#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdbool.h>

// 공유 변수
int noonchi = 1;                // 눈치 게임의 현재 숫자(외쳐야 할 숫자)
int n;                          // 총 스레드(참가자) 수
bool game_over = false;         // 게임 종료 여부
bool* spoken_numbers;           // 각 숫자가 이미 외쳐졌는지 여부를 추적하는 배열 
int current_turn = 0;           // 현재 차례 (0부터 n-1)
int unchanged_turns = 0;        // 연속으로 변경 없이 지난 턴 수 (데드락 감지용)
int current_game_turn = 0;      // 전체 게임 진행 턴 번호

// 뮤텍스와 조건 변수 선언 (동기화)
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;      // 공유 데이터 접근 보호용 뮤텍스
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;         // 스레드 간 신호 전달용 조건 변수 

// 각 스레드의 정보를 저장하는 구조체
typedef struct {
    int id;                  // 스레드 ID (1부터 시작)
    int k;                   // 스레드가 외치고 싶은 숫자 (1부터 n-1 사이)
    bool has_spoken;         // 이미 말했는지 여부
    int last_active_turn;    // 마지막으로 활성화된 턴 번호
} ThreadInfo;

ThreadInfo* thread_info;  // 스레드 정보 배열

// noonchi부터 n-1 사이에서 아직 외쳐지지 않은 랜덤한 숫자 선택 - 스레드가 원하는 k 값이 이미 외쳐졌거나 이미 지나간 상황일 때 새로운 k 값을 선택하기 위한 함수이다. 
int choose_random_available_number(int start, int end) {
    
    // 동적 배열 할당 - 대규모 스레드 수를 지원하기 위해 고정 크기 대신 동적 배열 사용
    int* available = (int*)malloc((end - start + 1) * sizeof(int));
    if (!available) {
        printf("Memory allocation failed in choose_random_available_number\n");
        return -1;  // 메모리 할당 실패 시 -1 반환
    }
    
    int count = 0;
    
    // 사용 가능한 숫자들을 배열에 수집 - spoken_numbers 배열을 확인하여 아직 외쳐지지 않은 숫자만 선택한다. 
    for (int i = start; i <= end; i++) {
        if (!spoken_numbers[i]) {
            available[count++] = i;
        }
    }
    
    // 사용 가능한 숫자가 없으면 -1 반환
    if (count == 0) {
        free(available);
        return -1;
    }
    
    // 사용 가능한 숫자 중 랜덤하게 선택
    int idx = rand() % count;
    int result = available[idx];
    
    // 동적 배열 해제 
    free(available);
    
    return result;
}

// 현재 noonchi에 맞는 스레드가 있는지 확인 - 데드락 감지용 
bool check_for_noonchi_match() {
    for (int i = 0; i < n; i++) {       // 아직 말하지 않았고, k 값이 현재 noonchi와 일치하는 스레드 검색 
        if (!thread_info[i].has_spoken && thread_info[i].k == noonchi) {
            return true;
        }
    }
    return false;
}

// 가장 최근에 활성화된 스레드 찾기 (아직 말하지 않은 스레드 중) - 데드락 해결용 
int find_most_recent_active_thread() {
    int most_recent_thread = -1;
    int most_recent_turn = -1;
    
    for (int i = 0; i < n; i++) {       // 아직 말하지 않았고, 가장 최근에 활성회된 스레드 찾기 
        if (!thread_info[i].has_spoken &&
            thread_info[i].last_active_turn > most_recent_turn) {
            most_recent_turn = thread_info[i].last_active_turn;
            most_recent_thread = i;
        }
    }
    
    return most_recent_thread;
}

// 눈치 게임 스레드 함수 - 차례가 되었을 때 외치고, 데드락 감지 및 해결을 위한 로직을 포함 
void* noonchi_game(void* arg) {
    ThreadInfo* info = (ThreadInfo*)arg;
    int thread_idx = info->id - 1;          // 0-based 인덱스로 변환
    
    while (!game_over) {
        pthread_mutex_lock(&mutex);         // Critical section 진입 - 공유 데이터 접근 보호 
        
        // 게임이 이미 종료되었는지 확인
        if (game_over || noonchi >= n) {
            pthread_mutex_unlock(&mutex);   
            break;
        }
        
        // 내 차례인지 확인
        if (current_turn == thread_idx) {
            // 마지막 활성 턴 업데이트
            info->last_active_turn = current_game_turn++;
            
            // 이미 말했으면 차례만 넘김
            if (info->has_spoken) {
                unchanged_turns++;                          // 변화 없는 턴 카운트 증가 
                current_turn = (current_turn + 1) % n;      // 다음 스레드로 차례를 넘김
                pthread_cond_broadcast(&cond);              // 모든 대기 중인 스레드에게 알림 
                pthread_mutex_unlock(&mutex);
                continue;
            }
            
            // ============ CRITICAL SECTION 시작 ============
            // 1. 현재 noonchi와 내 k 비교
            if (info->k == noonchi) {
                // 내 숫자가 현재 noonchi와 일치하면 말하기
                printf("Thread %d: My k=%d, current noonchi=%d\n", info->id, info->k, noonchi);
                spoken_numbers[noonchi] = true;         // 숫자 외침 
                noonchi++;                              // 다음 noonchi로 증가 
                info->has_spoken = true;                // 외쳐짐으로 처리 
                unchanged_turns = 0;                    // 변화가 있었으므로 리셋
                
                // 게임 종료 확인 - noonchi가 n에 도달하면 종료 
                if (noonchi >= n) {
                    game_over = true;
                    printf("Game over! Final noonchi=%d\n", noonchi);
                    pthread_cond_broadcast(&cond);      // 모든 스레드에게 게임 종료 알림 
                    pthread_mutex_unlock(&mutex);
                    break;
                }
            }
            else if (info->k < noonchi || spoken_numbers[info->k]) {
                // 내 숫자가 이미 지나갔거나 다른 스레드가 말했으면 전략 변경
                int old_k = info->k;
                int new_k = choose_random_available_number(noonchi, n-1);
                
                if (new_k != -1) {
                    info->k = new_k;               // 새로운 k 값으로 전략 변경 
                    printf("Thread %d: Changing strategy from k=%d to k=%d\n", info->id, old_k, info->k);
                    unchanged_turns = 0;            // 변화가 있었으므로 리셋
                } else {
                    // 더 이상 사용 가능한 숫자가 없으면 게임에서 제외
                    printf("Thread %d: No available numbers to choose\n", info->id);
                    info->has_spoken = true;        // 말할 수 없으므로 제외
                }
            } else {
                // k > noonchi일 경우 아무 행동 없이 차례 넘김
                unchanged_turns++;                  // 변화 없는 턴 카운트 증가 
            }
            // ======= CRITICAL SECTION 종료 =======
            
            // 데드락 감지 및 해결
            if (unchanged_turns >= n * 2) {  // 모든 스레드가 2번 이상 아무 변화 없이 지나갔다면
                // 현재 noonchi에 맞는 스레드가 없는지 확인
                if (!check_for_noonchi_match()) {
                    // 가장 최근에 활성화된 스레드 찾기 (우선순위 기반 선택)
                    int most_recent_thread = find_most_recent_active_thread();
                    
                    if (most_recent_thread != -1) {
                        // 가장 최근 스레드의 전략 강제 변경 - 데드락 해결 
                        int old_k = thread_info[most_recent_thread].k;
                        thread_info[most_recent_thread].k = noonchi;
                        printf("Thread %d: Forced strategy change from k=%d to k=%d to progress game (most recent thread)\n",
                                most_recent_thread+1, old_k, noonchi);
                        unchanged_turns = 0;        // 변화가 있었으므로 데드락 카운터 리셋
                    } else {
                        // 변경할 스레드를 찾지 못했다면 게임 종료
                        printf("No more threads can speak. Ending game.\n");
                        noonchi = n;
                        game_over = true;
                    }
                }
            }
            
            // 다음 스레드로 차례 넘김
            current_turn = (current_turn + 1) % n;
            pthread_cond_broadcast(&cond);          // 모든 대기 중인 스레드에게 알림 
        } else {
            // 내 차례가 아니면 대기
            pthread_cond_wait(&cond, &mutex);       // 차례가 돌아올 때까지 대기기
        }
        
        pthread_mutex_unlock(&mutex);               // Critical section 종료 
    }
    
    // 게임 종료 처리 - 패배자 출력 
    pthread_mutex_lock(&mutex);
    if (!info->has_spoken && noonchi >= n) {
        printf("Thread %d loses (k=%d, final noonchi=%d)\n", info->id, info->k, noonchi);
    }
    pthread_mutex_unlock(&mutex);
    
    return NULL;
}

// 메인 함수 - 게임 초기화 및 스레드 생성/관리 
int main(int argc, char* argv[]) {
    if (argc != 2) {            // 명령줄 인자 확인
        printf("Usage: %s <number_of_threads>\n", argv[0]);
        return 1;
    }
    
    // 스레드 수 파라미터 받기
    n = atoi(argv[1]);
    if (n <= 1) {
        printf("Number of threads must be greater than 1\n");
        return 1;
    }
    
    // 난수 생성기 초기화
    srand(time(NULL));
    
    // 스레드 배열 및 정보 구조체 배열 할당
    pthread_t* threads = (pthread_t*)malloc(n * sizeof(pthread_t));
    thread_info = (ThreadInfo*)malloc(n * sizeof(ThreadInfo));
    spoken_numbers = (bool*)calloc(n, sizeof(bool));
    
    // 메모리 할당 실패 시 
    if (!threads || !thread_info || !spoken_numbers) {
        printf("Memory allocation failed\n");
        return 1;
    }
    
    printf("Noonchi game starting with %d threads\n", n);
    
    // 각 스레드의 정보 초기화
    for (int i = 0; i < n; i++) {
        thread_info[i].id = i + 1;
        thread_info[i].k = rand() % (n - 1) + 1;  // 1부터 n-1 사이의 랜덤 숫자
        thread_info[i].has_spoken = false;
        thread_info[i].last_active_turn = -1;  // 아직 활성화되지 않음
        
        printf("Thread %d wants to say number %d\n", thread_info[i].id, thread_info[i].k);
    }
    
    // 스레드 속성 설정 - 스택 크기 증가
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) != 0) {
        perror("pthread_attr_init failed");
        return 1;
    }
    
    // 스택 크기를 기본값보다 크게 설정 (8MB)
    if (pthread_attr_setstacksize(&attr, 8 * 1024 * 1024) != 0) {
        perror("pthread_attr_setstacksize failed");
        return 1;
    }
    
    // 게임 스레드 생성
    for (int i = 0; i < n; i++) {
        if (pthread_create(&threads[i], &attr, noonchi_game, &thread_info[i]) != 0) {
            perror("Failed to create thread");
            return 1;
        }
    }
    
    // 스레드 속성 해제
    pthread_attr_destroy(&attr);
    
    // 모든 게임 스레드가 완료될 때까지 대기
    for (int i = 0; i < n; i++) {
        pthread_join(threads[i], NULL);
    }
    
    printf("Noonchi game finished, final noonchi: %d\n", noonchi);
    
    // 자원 해제
    free(threads);
    free(thread_info);
    free(spoken_numbers);
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&cond);
    
    return 0;
}