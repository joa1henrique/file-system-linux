#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <sys/time.h>
#include <errno.h>
#include <math.h>

#define HUGE_PAGE_SIZE (2 * 1024 * 1024)  // 2 MB
// Capacidade em números uint32_t nessa huge page:
#define HUGE_CAPACITY (HUGE_PAGE_SIZE / sizeof(uint32_t))

// Definição do superbloco
struct superbloco {
    uint32_t tamanho_total;      // Tamanho total do sistema de arquivos (1 GB)
    uint32_t espaco_livre;       // Espaço livre em bytes
    uint32_t num_arquivos;       // Número de arquivos no diretório raiz
};

// Definição de uma entrada na tabela de arquivos
struct arquivo {
    char nome[32];               // Nome do arquivo (tamanho limitado)
    uint32_t tamanho;            // Tamanho do arquivo em bytes
    uint32_t inicio;             // Posição inicial no disco
};

// -----------------------------------------------------------------------------
// Funções básicas do sistema de arquivos (criar, apagar, listar, ler, etc.)
// (As funções abaixo são idênticas às versões anteriores.)

void inicializar_sistema_arquivos(const char *caminho) {
    int fd = open(caminho, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        perror("Erro ao abrir o arquivo");
        exit(EXIT_FAILURE);
    }
    struct superbloco sb = {
        .tamanho_total = 1073741824, // 1 GB
        .espaco_livre = 1073741824 - sizeof(struct superbloco),
        .num_arquivos = 0
    };
    if (write(fd, &sb, sizeof(struct superbloco)) != sizeof(struct superbloco)) {
        perror("Erro ao escrever o superbloco");
        close(fd);
        exit(EXIT_FAILURE);
    }
    struct arquivo tabela[100];
    memset(tabela, 0, sizeof(tabela));
    if (write(fd, tabela, sizeof(tabela)) != sizeof(tabela)) {
        perror("Erro ao escrever a tabela de arquivos");
        close(fd);
        exit(EXIT_FAILURE);
    }
    close(fd);
    printf("Sistema de arquivos inicializado com sucesso em %s!\n", caminho);
}

void criar_arquivo(const char *caminho, const char *nome, uint32_t tamanho) {
    int fd = open(caminho, O_RDWR);
    if (fd < 0) { perror("Erro ao abrir o arquivo"); exit(EXIT_FAILURE); }
    struct superbloco sb;
    lseek(fd, 0, SEEK_SET);
    read(fd, &sb, sizeof(struct superbloco));
    struct arquivo tabela[100];
    lseek(fd, sizeof(struct superbloco), SEEK_SET);
    read(fd, tabela, sizeof(tabela));
    if (tamanho * sizeof(uint32_t) > sb.espaco_livre) {
        printf("Espaço insuficiente no sistema de arquivos.\n");
        close(fd);
        return;
    }
    int indice_livre = -1;
    for (int i = 0; i < 100; i++) {
        if (tabela[i].nome[0] == '\0') { indice_livre = i; break; }
    }
    if (indice_livre == -1) { printf("Número máximo de arquivos atingido.\n"); close(fd); return; }
    strncpy(tabela[indice_livre].nome, nome, 32);
    tabela[indice_livre].tamanho = tamanho * sizeof(uint32_t);
    uint32_t inicio_dados = lseek(fd, 0, SEEK_END);
    tabela[indice_livre].inicio = inicio_dados;
    sb.espaco_livre -= tamanho * sizeof(uint32_t);
    sb.num_arquivos++;
    srand((unsigned) time(NULL));
    for (uint32_t i = 0; i < tamanho; i++) {
        uint32_t numero = (uint32_t) rand();
        printf("Escrevendo valor: %u\n", numero);
        write(fd, &numero, sizeof(uint32_t));
    }
    lseek(fd, 0, SEEK_SET);
    write(fd, &sb, sizeof(struct superbloco));
    write(fd, tabela, sizeof(tabela));
    close(fd);
    printf("Arquivo '%s' criado com sucesso.\n", nome);
}

void apagar_arquivo(const char *caminho, const char *nome) {
    int fd = open(caminho, O_RDWR);
    if (fd < 0) { perror("Erro ao abrir o arquivo"); exit(EXIT_FAILURE); }
    struct superbloco sb;
    lseek(fd, 0, SEEK_SET);
    read(fd, &sb, sizeof(struct superbloco));
    struct arquivo tabela[100];
    lseek(fd, sizeof(struct superbloco), SEEK_SET);
    read(fd, tabela, sizeof(tabela));
    int indice_arquivo = -1;
    for (int i = 0; i < 100; i++) {
        if (strcmp(tabela[i].nome, nome) == 0) { indice_arquivo = i; break; }
    }
    if (indice_arquivo == -1) { printf("Arquivo '%s' não encontrado.\n", nome); close(fd); return; }
    sb.espaco_livre += tabela[indice_arquivo].tamanho;
    sb.num_arquivos--;
    memset(&tabela[indice_arquivo], 0, sizeof(struct arquivo));
    lseek(fd, 0, SEEK_SET);
    write(fd, &sb, sizeof(struct superbloco));
    write(fd, tabela, sizeof(tabela));
    close(fd);
    printf("Arquivo '%s' apagado com sucesso.\n", nome);
}

void listar_arquivos(const char *caminho) {
    int fd = open(caminho, O_RDWR);
    if (fd < 0) { perror("Erro ao abrir o arquivo"); exit(EXIT_FAILURE); }
    struct superbloco sb;
    lseek(fd, 0, SEEK_SET);
    read(fd, &sb, sizeof(struct superbloco));
    struct arquivo tabela[100];
    lseek(fd, sizeof(struct superbloco), SEEK_SET);
    read(fd, tabela, sizeof(tabela));
    printf("Arquivos no sistema:\n");
    for (int i = 0; i < 100; i++) {
        if (tabela[i].nome[0] != '\0') {
            printf("- %s (%u bytes)\n", tabela[i].nome, tabela[i].tamanho);
        }
    }
    printf("Espaço total: %u bytes\n", sb.tamanho_total);
    printf("Espaço livre: %u bytes\n", sb.espaco_livre);
    close(fd);
}

void ler_nome_inicio_fim(const char *caminho, const char *nome, uint32_t inicio, uint32_t fim) {
    int fd = open(caminho, O_RDWR);
    if (fd < 0) { perror("Erro ao abrir o arquivo"); exit(EXIT_FAILURE); }
    struct arquivo tabela[100];
    lseek(fd, sizeof(struct superbloco), SEEK_SET);
    read(fd, tabela, sizeof(tabela));
    int indice_arquivo = -1;
    for (int i = 0; i < 100; i++) {
        if (strcmp(tabela[i].nome, nome) == 0) { indice_arquivo = i; break; }
    }
    if (indice_arquivo == -1) { printf("Arquivo '%s' não encontrado.\n", nome); close(fd); return; }
    if (inicio >= fim || fim > tabela[indice_arquivo].tamanho / sizeof(uint32_t)) {
        printf("Intervalo inválido.\n");
        close(fd);
        return;
    }
    lseek(fd, tabela[indice_arquivo].inicio + inicio * sizeof(uint32_t), SEEK_SET);
    printf("Sublista do arquivo '%s' (índices %u a %u):\n", nome, inicio, fim - 1);
    for (uint32_t i = inicio; i < fim; i++) {
        uint32_t numero;
        read(fd, &numero, sizeof(uint32_t));
        printf("%u ", numero);
    }
    printf("\n");
    close(fd);
}

void concatenar(const char *caminho, const char *nome1, const char *nome2) {
    int fd_main = open(caminho, O_RDWR);
    if (fd_main < 0) { perror("Erro ao abrir o arquivo principal"); exit(EXIT_FAILURE); }
    struct arquivo tabela[100];
    lseek(fd_main, sizeof(struct superbloco), SEEK_SET);
    read(fd_main, tabela, sizeof(tabela));
    int indice_arquivo1 = -1, indice_arquivo2 = -1;
    for (int i = 0; i < 100; i++) {
        if (strcmp(tabela[i].nome, nome1) == 0) { indice_arquivo1 = i; }
        if (strcmp(tabela[i].nome, nome2) == 0) { indice_arquivo2 = i; }
    }
    if (indice_arquivo1 == -1 || indice_arquivo2 == -1) {
        printf("Um dos arquivos não foi encontrado.\n");
        close(fd_main);
        return;
    }
    char nome_concatenado[32];
    snprintf(nome_concatenado, 32, "%s_%s", nome1, nome2);
    uint32_t tamanho_concatenado = tabela[indice_arquivo1].tamanho + tabela[indice_arquivo2].tamanho;
    struct superbloco sb;
    lseek(fd_main, 0, SEEK_SET);
    read(fd_main, &sb, sizeof(struct superbloco));
    if (tamanho_concatenado > sb.espaco_livre) {
        printf("Espaço insuficiente para concatenar os arquivos.\n");
        close(fd_main);
        return;
    }
    int indice_livre = -1;
    for (int i = 0; i < 100; i++) {
        if (tabela[i].nome[0] == '\0') { indice_livre = i; break; }
    }
    if (indice_livre == -1) { printf("Número máximo de arquivos atingido.\n"); close(fd_main); return; }
    strncpy(tabela[indice_livre].nome, nome_concatenado, 32);
    tabela[indice_livre].tamanho = tamanho_concatenado;
    uint32_t novo_inicio = lseek(fd_main, 0, SEEK_END);
    tabela[indice_livre].inicio = novo_inicio;
    int fd_read = open(caminho, O_RDONLY);
    if (fd_read < 0) { perror("Erro ao abrir o arquivo para leitura"); close(fd_main); return; }
    uint32_t numero;
    uint32_t offset_escrita = novo_inicio;
    ssize_t bytes_lidos;
    uint32_t tam_elem;
    // Função auxiliar para copiar dados (usada internamente)
    void copiar_dados(int inicio, uint32_t tamanho) {
        tam_elem = sizeof(uint32_t);
        uint32_t num_elementos = tamanho / tam_elem;
        lseek(fd_read, inicio, SEEK_SET);
        for (uint32_t i = 0; i < num_elementos; i++) {
            bytes_lidos = read(fd_read, &numero, tam_elem);
            if (bytes_lidos != tam_elem) {
                fprintf(stderr, "Erro na leitura (esperado %u bytes, lido %zd bytes).\n", tam_elem, bytes_lidos);
                close(fd_main);
                close(fd_read);
                exit(EXIT_FAILURE);
            }
            lseek(fd_main, offset_escrita, SEEK_SET);
            if (write(fd_main, &numero, tam_elem) != tam_elem) {
                perror("Erro na escrita do arquivo concatenado");
                close(fd_main);
                close(fd_read);
                exit(EXIT_FAILURE);
            }
            offset_escrita += tam_elem;
        }
    }
    copiar_dados(tabela[indice_arquivo1].inicio, tabela[indice_arquivo1].tamanho);
    copiar_dados(tabela[indice_arquivo2].inicio, tabela[indice_arquivo2].tamanho);
    sb.espaco_livre -= tamanho_concatenado;
    sb.num_arquivos = sb.num_arquivos - 2 + 1;
    memset(&tabela[indice_arquivo1], 0, sizeof(struct arquivo));
    memset(&tabela[indice_arquivo2], 0, sizeof(struct arquivo));
    lseek(fd_main, 0, SEEK_SET);
    write(fd_main, &sb, sizeof(struct superbloco));
    write(fd_main, tabela, sizeof(tabela));
    close(fd_read);
    close(fd_main);
    printf("Arquivos '%s' e '%s' concatenados com sucesso em '%s'.\n", nome1, nome2, nome_concatenado);
}

// -----------------------------------------------------------------------------
// NOVA IMPLEMENTAÇÃO: Ordenação usando uma HUGE PAGE de 2 MB e SWAP em disco
//
// A função abaixo realiza a ordenação dos números armazenados no arquivo
// identificado por "nome". Ela aloca uma huge page de 2 MB (usada exclusivamente
// para manter a lista de números a ser ordenada). Se a lista couber nessa área,
// a ordenação é feita in-memory com qsort. Caso contrário, realiza um external merge sort
// utilizando um arquivo de swap (chamado "swap.bin") para armazenar runs intermediárias.
// Apenas a huge page (2 MB) é utilizada para manter os dados em memória durante a ordenação.

int cmp_uint32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a;
    uint32_t y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

// Função auxiliar: realiza o merge de duas runs de forma chunked
// Lê um elemento de cada run por vez e escreve os dados mergeados no arquivo temporário (fd_temp)
// off1: offset da run 1 no arquivo swap
// len1: número de elementos da run 1
// off2: offset da run 2 no arquivo swap
// len2: número de elementos da run 2
// Retorna o número total de elementos mergeados (len1 + len2)
uint32_t merge_two_runs_chunked(int fd_swap, uint32_t off1, uint32_t len1,
                                uint32_t off2, uint32_t len2,
                                int fd_temp, uint32_t *huge_buffer) {
    uint32_t pos1 = 0, pos2 = 0;
    uint32_t buf_idx = 0;
    uint32_t current1 = 0, current2 = 0;
    // Se houver elementos na run1, lê o primeiro
    if (len1 > 0) {
        if (lseek(fd_swap, off1, SEEK_SET) < 0) {
            perror("Erro ao posicionar run1");
            exit(EXIT_FAILURE);
        }
        if (read(fd_swap, &current1, sizeof(uint32_t)) != sizeof(uint32_t)) {
            perror("Erro ao ler elemento inicial de run1");
            exit(EXIT_FAILURE);
        }
    }
    // Se houver elementos na run2, lê o primeiro
    if (len2 > 0) {
        if (lseek(fd_swap, off2, SEEK_SET) < 0) {
            perror("Erro ao posicionar run2");
            exit(EXIT_FAILURE);
        }
        if (read(fd_swap, &current2, sizeof(uint32_t)) != sizeof(uint32_t)) {
            perror("Erro ao ler elemento inicial de run2");
            exit(EXIT_FAILURE);
        }
    }
    // Enquanto houver elementos em alguma run:
    while (pos1 < len1 || pos2 < len2) {
        if (pos1 < len1 && (pos2 >= len2 || current1 <= current2)) {
            huge_buffer[buf_idx++] = current1;
            pos1++;
            if (pos1 < len1) {
                if (lseek(fd_swap, off1 + pos1 * sizeof(uint32_t), SEEK_SET) < 0) {
                    perror("Erro ao reposicionar run1");
                    exit(EXIT_FAILURE);
                }
                if (read(fd_swap, &current1, sizeof(uint32_t)) != sizeof(uint32_t)) {
                    perror("Erro ao ler próximo elemento de run1");
                    exit(EXIT_FAILURE);
                }
            }
        } else if (pos2 < len2) {
            huge_buffer[buf_idx++] = current2;
            pos2++;
            if (pos2 < len2) {
                if (lseek(fd_swap, off2 + pos2 * sizeof(uint32_t), SEEK_SET) < 0) {
                    perror("Erro ao reposicionar run2");
                    exit(EXIT_FAILURE);
                }
                if (read(fd_swap, &current2, sizeof(uint32_t)) != sizeof(uint32_t)) {
                    perror("Erro ao ler próximo elemento de run2");
                    exit(EXIT_FAILURE);
                }
            }
        }
        // Se a huge page estiver cheia, escreve o bloco no arquivo temporário
        if (buf_idx == HUGE_CAPACITY) {
            if (write(fd_temp, huge_buffer, HUGE_PAGE_SIZE) != HUGE_PAGE_SIZE) {
                perror("Erro ao escrever bloco mergeado");
                exit(EXIT_FAILURE);
            }
            buf_idx = 0;
        }
    }
    // Escreve o que sobrou no buffer, se houver
    if (buf_idx > 0) {
        if (write(fd_temp, huge_buffer, buf_idx * sizeof(uint32_t)) != (ssize_t)(buf_idx * sizeof(uint32_t))) {
            perror("Erro ao escrever bloco final mergeado");
            exit(EXIT_FAILURE);
        }
    }
    return pos1 + pos2;
}

//função para ordenar os números de um arquivo, utilizando huge page e merge chunked para ordenação externa
void ordenar_lista(const char *caminho, const char *nome) {
    int fd = open(caminho, O_RDWR);
    if (fd < 0) {
        perror("Erro ao abrir o arquivo");
        exit(EXIT_FAILURE);
    }
    struct arquivo tabela[100];
    
    struct timeval inicio, fim;
    gettimeofday(&inicio, NULL);  
    
    lseek(fd, sizeof(struct superbloco), SEEK_SET);
    if (read(fd, tabela, sizeof(tabela)) != sizeof(tabela)) {
        perror("Erro ao ler a tabela de arquivos");
        close(fd);
        exit(EXIT_FAILURE);
    }
    int indice_arquivo = -1;
    for (int i = 0; i < 100; i++) {
        if (strcmp(tabela[i].nome, nome) == 0) {
            indice_arquivo = i;
            break;
        }
    }
    if (indice_arquivo == -1) {
        printf("Arquivo '%s' não encontrado.\n", nome);
        close(fd);
        return;
    }
    uint32_t tamanho_bytes = tabela[indice_arquivo].tamanho;
    uint32_t num_elementos = tamanho_bytes / sizeof(uint32_t);

    //aloca uma huge page de 2 MB para a ordenação
    uint32_t *huge_buffer = mmap(NULL, HUGE_PAGE_SIZE,
                                 PROT_READ | PROT_WRITE,
                                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB,
                                 -1, 0);
    if (huge_buffer == MAP_FAILED) {
        perror("Erro ao alocar huge page");
        close(fd);
        exit(EXIT_FAILURE);
    }

    if (num_elementos <= HUGE_CAPACITY) {
        //ordenação in-memory se os dados couberem na huge page
        lseek(fd, tabela[indice_arquivo].inicio, SEEK_SET);
        if (read(fd, huge_buffer, tamanho_bytes) != tamanho_bytes) {
            perror("Erro ao ler os dados do arquivo");
            munmap(huge_buffer, HUGE_PAGE_SIZE);
            close(fd);
            exit(EXIT_FAILURE);
        }
        qsort(huge_buffer, num_elementos, sizeof(uint32_t), cmp_uint32);
        lseek(fd, tabela[indice_arquivo].inicio, SEEK_SET);
        if (write(fd, huge_buffer, tamanho_bytes) != tamanho_bytes) {
            perror("Erro ao escrever os dados ordenados");
            munmap(huge_buffer, HUGE_PAGE_SIZE);
            close(fd);
            exit(EXIT_FAILURE);
        }
        printf("O arquivo '%s' foi ordenado com sucesso (in-memory).\n", nome);
    } else {
        // Ordenação externa: cria runs e realiza merge chunked
        char swap_nome[] = "swap.bin";
        int fd_swap = open(swap_nome, O_RDWR | O_CREAT | O_TRUNC, 0666);
        if (fd_swap < 0) {
            perror("Erro ao criar o arquivo de swap");
            munmap(huge_buffer, HUGE_PAGE_SIZE);
            close(fd);
            exit(EXIT_FAILURE);
        }
        //gera runs: cada run comporta até HUGE_CAPACITY elementos
        uint32_t run_size = HUGE_CAPACITY;
        uint32_t num_runs = (num_elementos + run_size - 1) / run_size;
        printf("Realizando ordenação externa com %u runs.\n", num_runs);
        uint32_t elem_lidos, offset_main = tabela[indice_arquivo].inicio;
        //vetores para armazenar o tamanho (em elementos) e offset (em bytes) de cada run
        uint32_t run_length[num_runs];
        uint32_t offsets[num_runs];
        for (uint32_t run = 0; run < num_runs; run++) {
            elem_lidos = ((run + 1) * run_size <= num_elementos) ? run_size : (num_elementos - run * run_size);
            lseek(fd, offset_main, SEEK_SET);
            if (read(fd, huge_buffer, elem_lidos * sizeof(uint32_t)) != (ssize_t)(elem_lidos * sizeof(uint32_t))) {
                perror("Erro ao ler dados para run");
                munmap(huge_buffer, HUGE_PAGE_SIZE);
                close(fd);
                close(fd_swap);
                exit(EXIT_FAILURE);
            }
            qsort(huge_buffer, elem_lidos, sizeof(uint32_t), cmp_uint32);
            if (write(fd_swap, huge_buffer, elem_lidos * sizeof(uint32_t)) != (ssize_t)(elem_lidos * sizeof(uint32_t))) {
                perror("Erro ao escrever run no swap");
                munmap(huge_buffer, HUGE_PAGE_SIZE);
                close(fd);
                close(fd_swap);
                exit(EXIT_FAILURE);
            }
            run_length[run] = elem_lidos;
            offsets[run] = (run == 0) ? 0 : offsets[run - 1] + run_length[run - 1] * sizeof(uint32_t);
            offset_main += elem_lidos * sizeof(uint32_t);
        }
        //cria um arquivo temporário para armazenar os resultados de merge
        int fd_temp = open("swap_temp.bin", O_RDWR | O_CREAT | O_TRUNC, 0666);
        if (fd_temp < 0) {
            perror("Erro ao criar arquivo temporário para merge");
            munmap(huge_buffer, HUGE_PAGE_SIZE);
            close(fd);
            close(fd_swap);
            exit(EXIT_FAILURE);
        }
        //merge runs 2 a 2 usando o merge_chunked
        while (num_runs > 1) {
            uint32_t new_num_runs = 0;
            uint32_t new_run_length[num_runs];
            uint32_t new_offsets[num_runs];
            new_offsets[0] = 0;
            //posicione o fd_temp no início
            lseek(fd_temp, 0, SEEK_SET);
            for (uint32_t i = 0; i < num_runs; i += 2) {
                if (i + 1 < num_runs) {
                    //realiza o merge das runs i e i+1 usando a huge page como buffer
                    uint32_t merged_len = merge_two_runs_chunked(fd_swap, offsets[i], run_length[i],
                                                                  offsets[i+1], run_length[i+1],
                                                                  fd_temp, huge_buffer);
                    new_run_length[new_num_runs] = merged_len;
                    new_num_runs++;
                } else {
                    //se houver run ímpar, copia-a para o fd_temp
                    uint32_t len = run_length[i];
                    //lseek e copia em blocos usando o huge_buffer
                    lseek(fd_swap, offsets[i], SEEK_SET);
                    uint32_t bytes_to_copy = len * sizeof(uint32_t);
                    uint32_t copied = 0;
                    while (copied < bytes_to_copy) {
                        uint32_t chunk = (bytes_to_copy - copied > HUGE_PAGE_SIZE) ? HUGE_PAGE_SIZE : (bytes_to_copy - copied);
                        if (read(fd_swap, huge_buffer, chunk) != chunk) {
                            perror("Erro ao ler run ímpar do swap");
                            exit(EXIT_FAILURE);
                        }
                        if (write(fd_temp, huge_buffer, chunk) != chunk) {
                            perror("Erro ao escrever run ímpar no temporário");
                            exit(EXIT_FAILURE);
                        }
                        copied += chunk;
                    }
                    new_run_length[new_num_runs] = len;
                    new_num_runs++;
                }
            }
            //atualiza os offsets para as novas runs no fd_temp (que agora contém o merge)
            new_offsets[0] = 0;
            for (uint32_t i = 1; i < new_num_runs; i++) {
                new_offsets[i] = new_offsets[i - 1] + new_run_length[i - 1] * sizeof(uint32_t);
            }
            //copia o conteúdo do fd_temp de volta para fd_swap
            lseek(fd_temp, 0, SEEK_SET);
            lseek(fd_swap, 0, SEEK_SET);
            //calcula o total de bytes da run mergeada
            uint32_t total_bytes = new_offsets[new_num_runs - 1] + new_run_length[new_num_runs - 1] * sizeof(uint32_t);
            char *temp_buffer = malloc(total_bytes);
            if (!temp_buffer) {
                perror("Erro ao alocar buffer para copiar merge");
                exit(EXIT_FAILURE);
            }
            if (read(fd_temp, temp_buffer, total_bytes) != total_bytes) {
                perror("Erro ao ler merge do temporário");
                free(temp_buffer);
                exit(EXIT_FAILURE);
            }
            if (write(fd_swap, temp_buffer, total_bytes) != total_bytes) {
                perror("Erro ao copiar merge de volta para swap");
                free(temp_buffer);
                exit(EXIT_FAILURE);
            }
            free(temp_buffer);
            //atualiza as variáveis para a próxima rodada
            num_runs = new_num_runs;
            for (uint32_t i = 0; i < num_runs; i++) {
                run_length[i] = new_run_length[i];
            }
            offsets[0] = 0;
            for (uint32_t i = 1; i < num_runs; i++) {
                offsets[i] = offsets[i - 1] + run_length[i - 1] * sizeof(uint32_t);
            }
            //trunca o arquivo temporário para 0 para a próxima rodada
            lseek(fd_temp, 0, SEEK_SET);
            ftruncate(fd_temp, 0);
        }
        //ao final, o swap contém a lista ordenada.
        //copia o resultado final do swap para o arquivo original.
        lseek(fd, tabela[indice_arquivo].inicio, SEEK_SET);
        lseek(fd_swap, 0, SEEK_SET);
        char buf[4096];
        ssize_t r;
        while ((r = read(fd_swap, buf, sizeof(buf))) > 0) {
            if (write(fd, buf, r) != r) {
                perror("Erro ao escrever resultado final no arquivo");
                exit(EXIT_FAILURE);
            }
        }
        printf("O arquivo '%s' foi ordenado com sucesso (externamente).\n", nome);

        close(fd_swap);
        close(fd_temp);
        remove(swap_nome);
        remove("swap_temp.bin"); //caso exista
    }
    gettimeofday(&fim, NULL);
    long tempo_decorrido = ((fim.tv_sec - inicio.tv_sec) * 1000) + ((fim.tv_usec - inicio.tv_usec) / 1000);
    printf("Tempo gasto: %ld ms\n", tempo_decorrido);
    
    munmap(huge_buffer, HUGE_PAGE_SIZE);
    close(fd);
}



//-----------------------------------------------------------------------------
//main
int main() {
    const char *caminho = "myfs.img";
    inicializar_sistema_arquivos(caminho);

    char entrada[100];
    char *comando;
    char *token;

    printf("\nOla, seja bem vind@ ao sistema de arquivos do Otavio e do Joao Henrique\n");
    printf("\nComandos disponiveis:\n");
    printf("---------------------------------------\n");
    printf("#######################################\n");
    printf("---------------------------------------\n");
    printf("*criar nome tam         | Cria arquivo com nome 'nome' e com 'tan' numeros (OBS.: o nome so pode ter ate 8 caracteres)\n");
    printf("*apagar nome            | Apaga arquivo com nome 'nome'\n");
    printf("*listar                 | Lista os arquivos, mostra o tamanho de cada um em bytes e, ao final, mostra o espaço total e o espaço disponivel\n");
    printf("*ordenar nome           | Ordena a lista presente no arquivo 'nome'\n");
    printf("*ler nome inicio fim    | Exibe a sublista do arquivo 'nome' O intervalo da lista é dado pelos argumentos 'inicio' e 'fim'\n");
    printf("*concatenar nome1 nome2 | Concatena as listas presentes nos arquivos 'nome1' e 'nome2' e insere a nova lista em concat??, os arquivos originais são apagados\n");
    printf("*sair                   | Sai do sistema de arquivos\n");
    printf("---------------------------------------\n");
    printf("#######################################\n");
    printf("---------------------------------------\n\n");

    while (1) {
        
        printf("\nDigite o comando que deseja utilizar:\n");
        
        fgets(entrada, sizeof(entrada), stdin);
        entrada[strcspn(entrada, "\n")] = '\0';
        comando = strtok(entrada, " ");
        if (comando == NULL) continue;
        if (strcmp(comando, "criar") == 0) {
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Nome faltando para o comando 'criar'.\n"); continue; }
            char *nome = token;
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Tamanho faltando para o comando 'criar'.\n"); continue; }
            uint32_t tamanho = atoi(token);
            criar_arquivo(caminho, nome, tamanho);
        } else if (strcmp(comando, "listar") == 0) {
            listar_arquivos(caminho);
        } else if (strcmp(comando, "apagar") == 0) {
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Nome faltando para o comando 'apagar'.\n"); continue; }
            char *nome = token;
            apagar_arquivo(caminho, nome);
        } else if (strcmp(comando, "ler") == 0) {
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Nome faltando para o comando 'ler'.\n"); continue; }
            char *nome = token;
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Início faltando para o comando 'ler'.\n"); continue; }
            uint32_t inicio = atoi(token);
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Fim faltando para o comando 'ler'.\n"); continue; }
            uint32_t fim = atoi(token);
            ler_nome_inicio_fim(caminho, nome, inicio, fim);
        } else if (strcmp(comando, "concatenar") == 0) {
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Nome1 faltando para o comando 'concatenar'.\n"); continue; }
            char *nome1 = token;
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Nome2 faltando para o comando 'concatenar'.\n"); continue; }
            char *nome2 = token;
            concatenar(caminho, nome1, nome2);
        } else if (strcmp(comando, "ordenar") == 0) {
            token = strtok(NULL, " ");
            if (token == NULL) { printf("Erro: Nome faltando para o comando 'ordenar'.\n"); continue; }
            char *nome = token;
            ordenar_lista(caminho, nome);
        } else if (strcmp(comando, "sair") == 0) {
            printf("Saindo...\n");
            break;
        } else {
            printf("Comando desconhecido: %s\n", comando);
        }
    }
    return 0;
}

