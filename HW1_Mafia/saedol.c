#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <stdlib.h>

// PID 문자열에서 정수 PID를 추출하는 함수
int extractPid(char *buffer);

// 프로세스와 마피아 목록 저장 배열
int processList[200];
int mafiaProcesses[200];
int mafiaCount = 0, citizenCount = 0, processCount = 0;

// confession.txt 파일 분석 함수
void analysisMafia(const char *filename);

int main()
{
    // 첫 번째 단계: 프로세스 생성 (자식 프로세스를 생성하여 부모 프로세스와 독립적으로 실행)
    int pid = fork();
    
    if (pid == 0){ // fork() 함수를 통해 반환된 값이 0이면 자식 프로세스의 코드 경로
        // 자식 프로세스에서 linuxtown_class 실행.
        execl("./linuxtown_class", "./linuxtown_class", NULL); // execl 함수를 이용하여 현재 실행 중인 프로세스(자식 프로세스)를 linuxtown_class로 교체 
        perror("execl 실행 실패");
        exit(1);
    }

    else if (pid > 0){ // fork() 함수를 통해 반환된 값이 0보다 크면 부모 프로세스의 코드 경로
        // 부모 프로세스에서 마피아 찾기 진행
        // 프로세스 생성 완료까지지 대기
        sleep(5);
        
        FILE *fp;
        char buffer[1024]; // 텍스트 데이터를 읽고 쓰기 위한 버퍼
        
        // 두 번째 단계: ps 명령으로 프로세스 목록 가져오기 (ps 명령어로 현재 실행 중인 프로세스 목록을 가져오고 grep 명령어로 linuxtown_class 프로세스를 찾음)
        fp = popen("ps|grep linuxtown_class", "r"); // popen 함수를 이용하여 쉘 명령어를 실행하고 결과를 파일 포인터로 받아옴 
        if (fp == NULL)
        {
            perror("프로세스 목록 가져오기 실패"); // 시스템 오류 메시지를 표준 오류로 출력 
            return 1;
        }
        
        // 세 번째 단계: 각 프로세스에 시그널 보내기
        while (fgets(buffer, sizeof(buffer), fp) != NULL)
        {
            // 프로세스 ID 추출
            int pid = extractPid(buffer);
            
            // SIGUSR1 시그널(10번) 보내기
            kill(pid, 10); // kill 함수를 이용하여 특정 프로세스에 시그널을 보냄
            
            // 처리한 프로세스 ID 저장
            processList[processCount++] = pid;
        }
        
        // 네 번째 단계: 마피아 반응 기다리기 (텍스트 파일에 쓰는 작업 기다리기)
        sleep(5);
        
        // 다섯 번째 단계: 마피아 식별
        analysisMafia("confession.txt");
        
        // 여섯 번째 단계: 결과 출력
        printf("mafia = %d\n", mafiaCount);
        printf("citizen = %d\n", citizenCount);
        printf("=== mafia list ===\n\n");
        for (int i = 0; i < mafiaCount; i++)
            printf("%d\n", mafiaProcesses[i]);
        
        pclose(fp);
        
        // 정리 및 종료
        sleep(5);
        return 0;
    }
    // 만약 pid < 0 이라면 프로세스 생성 실패를 의미 

}

// 프로세스 정보에서 PID 추출
int extractPid(char *buffer)
{
    int pid, is_number = 1;
    char *token;
    
    // 공백을 기준으로 문자열 토큰화
    token = strtok(buffer, " ");
    while (token != NULL)
    {
        is_number = 1;
        
        // 현재 토큰이 숫자로만 이루어졌는지 확인
        for (int i = 0; i < strlen(token); i++)
            if (!isdigit(token[i]))
                is_number = 0;
        
        // 숫자로만 이루어진 토큰을 PID로 사용
        if (is_number == 1)
        {
            pid = atoi(token);
            break;
        }
        token = strtok(NULL, " ");
    }
    return pid;
}

// confession.txt 파일 분석하여 마피아 식별하는 함수. condession.txt 파일을 한 줄씩 읽어 마피아 여부를 판단
void analysisMafia(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (fp == NULL)
    {
        perror("파일 열기 실패");
        exit(EXIT_FAILURE);
    }
    
    char buffer[1024];
    int pid_index = 0;
    
    // 파일의 각 줄을 읽어 마피아 여부 판단
    while (fgets(buffer, sizeof(buffer), fp) != NULL) // 열린 파일에서 한 줄씩 파일 내용 읽어옴 
    {
        // 첫 글자가 '!'인 경우 마피아로 식별
        if (buffer[0] == '!') // 마피아 프로세스가 SIGUSR1 시그널에 반응하면 특정 문자 '!'를 confession.txt 파일에 씀 
            mafiaProcesses[mafiaCount++] = processList[pid_index]; // 이를 이용하여 첫 글자가 !인 경우 마피아로 식별하고 배열에 저장
        else
            citizenCount++;
        
        pid_index++;
    }
    
    fclose(fp);
}