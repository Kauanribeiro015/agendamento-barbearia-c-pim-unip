/* PIM II - versao 2.1 - 11/11/2026. Interface DD-MM-AAAA e valores em centavos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <time.h>

#define MAX_CLIENTES 100
#define MAX_BARBEIROS 20
#define MAX_SERVICOS 50
#define MAX_AGENDAMENTOS 500

#define ARQ_CLIENTES "clientes.dat"
#define ARQ_BARBEIROS "barbeiros.dat"
#define ARQ_SERVICOS "servicos.dat"
#define ARQ_AGENDAMENTOS "agendamentos.dat"

/* Estruturas que armazenam os dados do sistema. */

typedef struct {
    int codigo;
    char nome[100];
    char telefone[20];
} Cliente;

typedef struct {
    int codigo;
    char nome[100];
    char especialidade[80];
} Barbeiro;

typedef struct {
    int codigo;
    char nome[80];
    long long precoCentavos;
    int duracao; /* em minutos */
} Servico;

typedef struct {
    int codigo;
    int codigoCliente;
    int codigoBarbeiro;
    int codigoServico;
    char data[11];    /* DD-MM-AAAA */
    char horario[6];  /* HH:MM */
    int status;       /* 1=Agendado 2=Concluido 3=Cancelado */
    int formaPagamento; /* 0=Nao pago 1=Dinheiro 2=PIX 3=Debito 4=Credito */
    long long valorCentavos;
    char observacao[120];
} Agendamento;

Cliente clientes[MAX_CLIENTES];
Barbeiro barbeiros[MAX_BARBEIROS];
Servico servicos[MAX_SERVICOS];
Agendamento agendamentos[MAX_AGENDAMENTOS];

int qtdClientes = 0;
int qtdBarbeiros = 0;
int qtdServicos = 0;
int qtdAgendamentos = 0;
int somenteLeitura = 0;

/* Funcoes de entrada de dados. */

int lerLinha(char *destino, size_t tamanho) {
    size_t usados = 0;
    int caractere;
    int excesso = 0;

    if (tamanho == 0) return 0;
    while ((caractere = getchar()) != '\n' && caractere != EOF) {
        if (caractere == '\r') {
            int proximo = getchar();
            if (proximo == '\n' || proximo == EOF) {
                caractere = proximo;
                break;
            }
            ungetc(proximo, stdin);
        }
        if (usados + 1 < tamanho) {
            destino[usados++] = (char)caractere;
        } else {
            excesso = 1;
        }
    }
    destino[usados] = '\0';
    if (usados > 0 && destino[usados - 1] == '\r') {
        destino[--usados] = '\0'; /* Aceita linhas com terminacao CRLF. */
    }
    if (caractere == EOF && usados == 0 && !excesso) return 0;
    return excesso ? -1 : 1;
}

void encerrarEntrada(void) {
    printf("\nEntrada encerrada. A operacao em andamento nao foi salva.\n");
    exit(EXIT_FAILURE);
}

void lerString(const char *mensagem, char *destino, size_t tamanho) {
    for (;;) {
        printf("%s", mensagem);
        int resultado = lerLinha(destino, tamanho);
        if (resultado == 0) encerrarEntrada();
        if (resultado < 0) { puts("Texto muito longo. Digite novamente."); continue; }
        size_t inicio = 0, fim = strlen(destino);
        while (isspace((unsigned char)destino[inicio])) inicio++;
        while (fim > inicio && isspace((unsigned char)destino[fim - 1])) fim--;
        memmove(destino, destino + inicio, fim - inicio);
        destino[fim - inicio] = '\0';
        if (destino[0]) return;
        puts("Valor nao pode ficar vazio.");
    }
}

int lerInt(const char *mensagem, int minimo, int maximo) {
    char entrada[100];
    char *fim;
    long valor;

    while (1) {
        printf("%s", mensagem);

        int resultado = lerLinha(entrada, sizeof(entrada));
        if (resultado == 0) encerrarEntrada();
        if (resultado < 0) {
            printf("Numero muito longo. Digite novamente.\n");
            continue;
        }
        errno = 0;
        valor = strtol(entrada, &fim, 10);
        int converteu = fim != entrada;

        while (isspace((unsigned char)*fim)) {
            fim++;
        }

        if (converteu && errno != ERANGE && *fim == '\0' && valor >= minimo && valor <= maximo) {
            return (int)valor;
        }

        printf("Digite um numero entre %d e %d.\n", minimo, maximo);
    }
}

int converterCentavos(const char *texto, long long *resultado) {
    long long reais = 0, centavos = 0;
    size_t i = 0;
    int casas = 0;
    if (!isdigit((unsigned char)texto[0])) return 0;
    while (isdigit((unsigned char)texto[i])) {
        reais = reais * 10 + texto[i++] - '0';
        if (reais > 1000000) return 0;
    }
    if (texto[i] == '.' || texto[i] == ',') {
        i++;
        while (isdigit((unsigned char)texto[i])) {
            if (++casas > 2) return 0;
            centavos = centavos * 10 + texto[i++] - '0';
        }
        if (!casas) return 0;
    }
    if (texto[i] != '\0') return 0;
    if (casas == 1) centavos *= 10;
    if (reais == 1000000 && centavos) return 0;
    *resultado = reais * 100 + centavos;
    return 1;
}

long long lerCentavos(const char *mensagem) {
    char entrada[80];
    long long valor;
    for (;;) {
        lerString(mensagem, entrada, sizeof(entrada));
        if (converterCentavos(entrada, &valor)) return valor;
        puts("Informe de 0 a 1000000 reais, com no maximo duas casas decimais.");
    }
}

void pausar(void) {
    char entrada[10];
    printf("\nPressione ENTER para continuar...");
    if (lerLinha(entrada, sizeof(entrada)) == 0) encerrarEntrada();
}

void limparTela(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

/* Validacao do telefone nacional com DDD. */
int normalizarTelefone(const char *entrada, char *destino, size_t tamanho) {
    char digitos[12];
    size_t n = 0;
    for (size_t i = 0; entrada[i]; i++) {
        unsigned char c = (unsigned char)entrada[i];
        if (isdigit(c)) {
            if (n >= sizeof(digitos) - 1) return 0;
            digitos[n++] = (char)c;
        } else if (c != '(' && c != ')' && c != '-' && c != ' ') {
            return 0;
        }
    }
    if ((n != 10 && n != 11) || n + 1 > tamanho) return 0;
    if (digitos[0] == '0' || digitos[1] == '0') return 0;
    digitos[n] = '\0';
    strcpy(destino, digitos);
    return 1;
}

void lerTelefone(const char *mensagem, char *destino, size_t tamanho) {
    char entrada[100];
    for (;;) {
        printf("%s", mensagem);
        int resultado = lerLinha(entrada, sizeof(entrada));
        if (resultado == 0) encerrarEntrada();
        if (resultado == 1 && normalizarTelefone(entrada, destino, tamanho))
            return;
        printf("Telefone invalido. Informe DDD e numero: 10 ou 11 digitos.\n");
    }
}

int telefoneValido(const char *telefone) {
    char normalizado[20];
    return normalizarTelefone(telefone, normalizado, sizeof(normalizado)) &&
           strcmp(telefone, normalizado) == 0;
}

/* Validacao de data e hora. */
int anoBissexto(int ano) {
    return ano % 400 == 0 || (ano % 4 == 0 && ano % 100 != 0);
}

int diasNoMes(int mes, int ano) {
    const int dias[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    if (mes < 1 || mes > 12) return 0;
    if (mes == 2 && anoBissexto(ano)) return 29;
    return dias[mes];
}

int dataValida(const char *data) {
    int ano, mes, dia;

    if (strlen(data) != 10) {
        return 0;
    }

    if (data[2] != '-' || data[5] != '-') {
        return 0;
    }

    for (int i = 0; i < 10; i++) {
        if (i == 2 || i == 5) continue;
        if (!isdigit((unsigned char)data[i])) return 0;
    }

    if (sscanf(data, "%2d-%2d-%4d", &dia, &mes, &ano) != 3) {
        return 0;
    }

    if (ano < 2000 || mes < 1 || mes > 12) {
        return 0;
    }

    return dia >= 1 && dia <= diasNoMes(mes, ano);
}

void lerData(char *data) {
    char entrada[100];
    while (1) {
        printf("Data (DD-MM-AAAA): ");
        int resultado = lerLinha(entrada, sizeof(entrada));
        if (resultado == 0) encerrarEntrada();

        if (resultado == 1 && dataValida(entrada)) {
            strcpy(data, entrada);
            return;
        }

        printf("Data invalida exemplo: 30-09-2026\n");
    }
}

int horaValida(const char *hora) {
    int h, m;

    if (strlen(hora) != 5 || hora[2] != ':') {
        return 0;
    }

    for (int i = 0; i < 5; i++) {
        if (i == 2) continue;
        if (!isdigit((unsigned char)hora[i])) return 0;
    }

    if (sscanf(hora, "%2d:%2d", &h, &m) != 2) {
        return 0;
    }

    return h >= 0 && h <= 23 && m >= 0 && m <= 59;
}

void lerHora(char *hora) {
    char entrada[100];
    while (1) {
        printf("Horario (HH:MM): ");
        int resultado = lerLinha(entrada, sizeof(entrada));
        if (resultado == 0) encerrarEntrada();

        if (resultado == 1 && horaValida(entrada)) {
            strcpy(hora, entrada);
            return;
        }

        printf("Horario invalido. Exemplo: 14:30\n");
    }
}

int horaParaMinutos(const char *hora) {
    int h, m;
    sscanf(hora, "%2d:%2d", &h, &m);
    return h * 60 + m;
}
long long dataHoraParaMinutos(const char *data, const char *hora) {
    int dia, mes, ano;
    sscanf(data, "%2d-%2d-%4d", &dia, &mes, &ano);
    long long anosAnteriores = ano - 1;
    long long dias = 365 * anosAnteriores + anosAnteriores / 4
                   - anosAnteriores / 100 + anosAnteriores / 400;
    for (int m = 1; m < mes; m++) dias += diasNoMes(m, ano);
    dias += dia - 1;
    return dias * 1440 + horaParaMinutos(hora);
}

/* Consulta o relogio local e valida o expediente da reserva. */
long long agoraEmMinutos(void) {
    time_t instante = time(NULL);
    struct tm *local = localtime(&instante);
    char data[11], hora[6];
    if (local == NULL || strftime(data, sizeof(data), "%d-%m-%Y", local) == 0 ||
        strftime(hora, sizeof(hora), "%H:%M", local) == 0) {
        fprintf(stderr, "Erro ao consultar o relogio do computador.\n");
        exit(EXIT_FAILURE);
    }
    return dataHoraParaMinutos(data, hora);
}

int horarioComercialValido(const char *data, const char *hora, int duracao) {
    if (!dataValida(data) || !horaValida(hora)) return 0;
    /* 01-01-0001 foi uma segunda-feira; domingo = 0. */
    long long dias = dataHoraParaMinutos(data, "00:00") / 1440;
    int diaSemana = (int)((dias + 1) % 7);
    int inicio = horaParaMinutos(hora);
    return diaSemana >= 2 && diaSemana <= 6 && duracao > 0 &&
           inicio >= 9 * 60 && inicio + duracao <= 18 * 60;
}

int validarReserva(const char *data, const char *hora, int duracao) {
    if (!horarioComercialValido(data, hora, duracao)) {
        printf("Reserva recusada: expediente de terca a sabado, das 09:00 as 18:00.\n");
        printf("O servico deve terminar ate as 18:00.\n");
        return 0;
    }
    if (dataHoraParaMinutos(data, hora) < agoraEmMinutos()) {
        printf("Reserva recusada: data ou horario no passado.\n");
        return 0;
    }
    return 1;
}

/* Funcoes de manipulacao de arquivos. */

/* Salva os dados de um conjunto em um arquivo .dat. */
int salvarArquivo(const char *nomeArquivo, const void *dados,
                  size_t tamanhoElemento, int quantidade) {
    const char assinatura[8] = "PIMC03";
    char temporario[256];
    unsigned int tamanho = (unsigned int)tamanhoElemento;
    if (snprintf(temporario, sizeof(temporario), "%s.tmp", nomeArquivo)
        >= (int)sizeof(temporario)) return 0;
    FILE *arquivo = fopen(temporario, "wb");
    if (!arquivo) {
        printf("Erro ao abrir arquivo temporario de %s.\n", nomeArquivo);
        return 0;
    }
    int ok = fwrite(assinatura, 1, sizeof(assinatura), arquivo) == sizeof(assinatura)
        && fwrite(&tamanho, sizeof(tamanho), 1, arquivo) == 1
        && fwrite(&quantidade, sizeof(quantidade), 1, arquivo) == 1
        && fwrite(dados, tamanhoElemento, (size_t)quantidade, arquivo) == (size_t)quantidade;
    if (fflush(arquivo) != 0) ok = 0;
    if (fclose(arquivo) != 0) ok = 0;
    if (ok && rename(temporario, nomeArquivo) == 0) return 1;
    remove(temporario);
    printf("Erro ao gravar %s; o arquivo anterior foi preservado.\n", nomeArquivo);
    return 0;
}
/* Funcoes para salvar os arquivos. */
int salvarDados(void) {
    if (somenteLeitura) {
        puts("Gravacao bloqueada. Verifique os arquivos antes de reiniciar.");
        return 0;
    }
    if (salvarArquivo(ARQ_CLIENTES, clientes, sizeof(Cliente), qtdClientes) &&
        salvarArquivo(ARQ_BARBEIROS, barbeiros, sizeof(Barbeiro), qtdBarbeiros) &&
        salvarArquivo(ARQ_SERVICOS, servicos, sizeof(Servico), qtdServicos) &&
        salvarArquivo(ARQ_AGENDAMENTOS, agendamentos, sizeof(Agendamento), qtdAgendamentos)) return 1;
    somenteLeitura = 1;
    puts("Operacao sem confirmacao de persistencia. Novas alteracoes foram bloqueadas.");
    return 0;
}
/* Carrega os arquivos existentes. */
int carregarArquivo(const char *nomeArquivo, void *dados,
                    size_t tamanhoElemento, int capacidade) {
    const char esperado[8] = "PIMC03";
    char assinatura[8];
    unsigned int tamanho = 0;
    int quantidade = 0;
    errno = 0;
    FILE *arquivo = fopen(nomeArquivo, "rb");
    if (!arquivo) return errno == ENOENT ? 0 : -1;
    int ok = fread(assinatura, 1, sizeof(assinatura), arquivo) == sizeof(assinatura)
        && memcmp(assinatura, esperado, sizeof(assinatura)) == 0
        && fread(&tamanho, sizeof(tamanho), 1, arquivo) == 1
        && tamanho == tamanhoElemento
        && fread(&quantidade, sizeof(quantidade), 1, arquivo) == 1
        && quantidade >= 0 && quantidade <= capacidade;
    if (ok) ok = fread(dados, tamanhoElemento, (size_t)quantidade, arquivo) == (size_t)quantidade;
    if (ok) ok = fgetc(arquivo) == EOF && !ferror(arquivo);
    if (fclose(arquivo) != 0) ok = 0;
    if (!ok) printf("Arquivo invalido, incompleto ou de outra versao: %s.\n", nomeArquivo);
    return ok ? quantidade : -1;
}
/* Recupera as estruturas e as quantidades de registros. */
int dadosConsistentes(void);

int carregarDados(void) {
    const char *nomes[] = {ARQ_CLIENTES, ARQ_BARBEIROS, ARQ_SERVICOS, ARQ_AGENDAMENTOS};
    int existentes = 0;
    for (int i = 0; i < 4; i++) {
        FILE *arquivo = fopen(nomes[i], "rb");
        if (arquivo) { existentes++; fclose(arquivo); }
        else if (errno != ENOENT) { somenteLeitura = 1; return 0; }
    }
    if (existentes != 0 && existentes != 4) {
        puts("Conjunto incompleto: restaure os quatro arquivos da mesma copia de seguranca.");
        somenteLeitura = 1;
        return 0;
    }
    qtdClientes = carregarArquivo(ARQ_CLIENTES, clientes, sizeof(Cliente), MAX_CLIENTES);
    qtdBarbeiros = carregarArquivo(ARQ_BARBEIROS, barbeiros, sizeof(Barbeiro), MAX_BARBEIROS);
    qtdServicos = carregarArquivo(ARQ_SERVICOS, servicos, sizeof(Servico), MAX_SERVICOS);
    qtdAgendamentos = carregarArquivo(ARQ_AGENDAMENTOS, agendamentos, sizeof(Agendamento), MAX_AGENDAMENTOS);
    if (qtdClientes < 0 || qtdBarbeiros < 0 || qtdServicos < 0 ||
        qtdAgendamentos < 0 || !dadosConsistentes()) {
        somenteLeitura = 1;
        puts("Inicializacao interrompida. Nenhum arquivo sera sobrescrito.");
        return 0;
    }
    return 1;
}

/* funcoes de busca */

int buscarCliente(int codigo) {
    for (int i = 0; i < qtdClientes; i++) {
        if (clientes[i].codigo == codigo) {
            return i;
        }
    }
    return -1;
}

int buscarBarbeiro(int codigo) {
    for (int i = 0; i < qtdBarbeiros; i++) {
        if (barbeiros[i].codigo == codigo) {
            return i;
        }
    }
    return -1;
}

int buscarServico(int codigo) {
    for (int i = 0; i < qtdServicos; i++) {
        if (servicos[i].codigo == codigo) {
            return i;
        }
    }
    return -1;
}

int buscarAgendamento(int codigo) {
    for (int i = 0; i < qtdAgendamentos; i++) {
        if (agendamentos[i].codigo == codigo) {
            return i;
        }
    }
    return -1;
}

int dadosConsistentes(void) {
    for (int i = 0; i < qtdClientes; i++) {
        if (clientes[i].codigo <= 0 || clientes[i].codigo >= 1000000 ||
            !memchr(clientes[i].nome, 0, sizeof(clientes[i].nome)) || !clientes[i].nome[0] ||
            !memchr(clientes[i].telefone, 0, sizeof(clientes[i].telefone)) ||
            !telefoneValido(clientes[i].telefone)) return 0;
        for (int j = 0; j < i; j++) if (clientes[j].codigo == clientes[i].codigo) return 0;
    }
    for (int i = 0; i < qtdBarbeiros; i++) {
        if (barbeiros[i].codigo <= 0 || barbeiros[i].codigo >= 1000000 ||
            !memchr(barbeiros[i].nome, 0, sizeof(barbeiros[i].nome)) || !barbeiros[i].nome[0] ||
            !memchr(barbeiros[i].especialidade, 0, sizeof(barbeiros[i].especialidade)) ||
            !barbeiros[i].especialidade[0]) return 0;
        for (int j = 0; j < i; j++) if (barbeiros[j].codigo == barbeiros[i].codigo) return 0;
    }
    for (int i = 0; i < qtdServicos; i++) {
        if (servicos[i].codigo <= 0 || servicos[i].codigo >= 1000000 ||
            !memchr(servicos[i].nome, 0, sizeof(servicos[i].nome)) || !servicos[i].nome[0] ||
            servicos[i].precoCentavos < 0 || servicos[i].precoCentavos > 100000000 ||
            servicos[i].duracao < 1 || servicos[i].duracao > 1440) return 0;
        for (int j = 0; j < i; j++) if (servicos[j].codigo == servicos[i].codigo) return 0;
    }
    for (int i = 0; i < qtdAgendamentos; i++) {
        Agendamento *a = &agendamentos[i];
        if (a->codigo <= 0 || a->codigo >= 1000000 ||
            buscarCliente(a->codigoCliente) < 0 || buscarBarbeiro(a->codigoBarbeiro) < 0 ||
            buscarServico(a->codigoServico) < 0 ||
            !memchr(a->data, 0, sizeof(a->data)) || !dataValida(a->data) ||
            !memchr(a->horario, 0, sizeof(a->horario)) || !horaValida(a->horario) ||
            !memchr(a->observacao, 0, sizeof(a->observacao)) ||
            a->status < 1 || a->status > 3 || a->valorCentavos < 0 ||
            a->valorCentavos > 100000000 ||
            (a->status == 2 ? (a->formaPagamento < 1 || a->formaPagamento > 4) : a->formaPagamento != 0)) return 0;
        for (int j = 0; j < i; j++) if (agendamentos[j].codigo == a->codigo) return 0;
    }
    return 1;
}
int clientePossuiAgendamento(int codigo) {
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigoCliente == codigo) return 1;
    return 0;
}

int barbeiroPossuiAgendamento(int codigo) {
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigoBarbeiro == codigo) return 1;
    return 0;
}

int servicoPossuiAgendamento(int codigo) {
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigoServico == codigo) return 1;
    return 0;
}

/* Funcoes para gerar os codigos dos registros. */
int proximoCodigoCliente(void) {
    int maior = 0;
    for (int i = 0; i < qtdClientes; i++)
        if (clientes[i].codigo > maior) maior = clientes[i].codigo;
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigoCliente > maior) maior = agendamentos[i].codigoCliente;
    return maior + 1;
}

int proximoCodigoBarbeiro(void) {
    int maior = 0;
    for (int i = 0; i < qtdBarbeiros; i++)
        if (barbeiros[i].codigo > maior) maior = barbeiros[i].codigo;
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigoBarbeiro > maior) maior = agendamentos[i].codigoBarbeiro;
    return maior + 1;
}

int proximoCodigoServico(void) {
    int maior = 0;
    for (int i = 0; i < qtdServicos; i++)
        if (servicos[i].codigo > maior) maior = servicos[i].codigo;
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigoServico > maior) maior = agendamentos[i].codigoServico;
    return maior + 1;
}

int proximoCodigoAgendamento(void) {
    int maior = 0;
    for (int i = 0; i < qtdAgendamentos; i++)
        if (agendamentos[i].codigo > maior) maior = agendamentos[i].codigo;
    return maior + 1;
}

/* funcoes de listagem */

void listarClientes(void) {
    printf("\n========== CLIENTES ==========\n");

    int encontrou = 0;

    for (int i = 0; i < qtdClientes; i++) {
        encontrou = 1;
        printf("Codigo: %d | Nome: %s | Telefone: %s\n",
               clientes[i].codigo,
               clientes[i].nome,
               clientes[i].telefone);
    }

    if (!encontrou) printf("Nenhum cliente cadastrado.\n");
}

void listarBarbeiros(void) {
    printf("\n========== BARBEIROS ==========\n");

    int encontrou = 0;

    for (int i = 0; i < qtdBarbeiros; i++) {
        encontrou = 1;
        printf("Codigo: %d | Nome: %s | Especialidade: %s\n",
               barbeiros[i].codigo,
               barbeiros[i].nome,
               barbeiros[i].especialidade);
    }

    if (!encontrou) printf("Nenhum barbeiro cadastrado.\n");
}

void listarServicos(void) {
    printf("\n========== SERVICOS ==========\n");

    int encontrou = 0;

    for (int i = 0; i < qtdServicos; i++) {
        encontrou = 1;
        printf("Codigo: %d | %s | R$ %.2f | %d min\n",
               servicos[i].codigo,
               servicos[i].nome,
               servicos[i].precoCentavos / 100.0,
               servicos[i].duracao);
    }

    if (!encontrou) printf("Nenhum servico cadastrado.\n");
}

const char *textoStatus(int status) {
    switch (status) {
        case 1: return "Agendado";
        case 2: return "Concluido";
        case 3: return "Cancelado";
        default: return "Desconhecido";
    }
}

const char *textoPagamento(int forma) {
    switch (forma) {
        case 1: return "Dinheiro";
        case 2: return "PIX";
        case 3: return "Debito";
        case 4: return "Credito";
        default: return "Nao pago";
    }
}

void mostrarAgendamentoIndice(int i) {
    int ic = buscarCliente(agendamentos[i].codigoCliente);
    int ib = buscarBarbeiro(agendamentos[i].codigoBarbeiro);
    int is = buscarServico(agendamentos[i].codigoServico);

    printf("\nAgendamento %d\n", agendamentos[i].codigo);
    printf("Cliente:   %s\n", ic >= 0 ? clientes[ic].nome : "Nao encontrado");
    printf("Barbeiro:  %s\n", ib >= 0 ? barbeiros[ib].nome : "Nao encontrado");
    printf("Servico:   %s\n", is >= 0 ? servicos[is].nome : "Nao encontrado");
    printf("Data:      %s\n", agendamentos[i].data);
    printf("Horario:   %s\n", agendamentos[i].horario);
    printf("Status:    %s\n", textoStatus(agendamentos[i].status));
    printf("Pagamento: %s\n", textoPagamento(agendamentos[i].formaPagamento));
    printf("Valor:     R$ %.2f\n", agendamentos[i].valorCentavos / 100.0);
    printf("Observacao: %s\n", agendamentos[i].observacao[0] ? agendamentos[i].observacao : "-" );
}

void listarAgendamentos(void) {
    printf("\n========== AGENDAMENTOS ==========\n");

    if (qtdAgendamentos == 0) {
        printf("Nenhum agendamento cadastrado.\n");
        return;
    }

    for (int i = 0; i < qtdAgendamentos; i++) {
        mostrarAgendamentoIndice(i);
    }
}

/* Funcoes de cadastro. */

void cadastrarCliente(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    if (qtdClientes >= MAX_CLIENTES) {
        printf("Limite de clientes atingido.\n");
        return;
    }

    Cliente *c = &clientes[qtdClientes];
    c->codigo = proximoCodigoCliente();
    if (c->codigo >= 1000000) { puts("Limite de codigos atingido."); return; }

    printf("\n========== CADASTRO DE CLIENTE ==========\n");
    printf("Codigo gerado: %d\n", c->codigo);
    lerString("Nome: ", c->nome, sizeof(c->nome));
    lerTelefone("Telefone: ", c->telefone, sizeof(c->telefone));

    qtdClientes++;
    if (!salvarDados()) return;
    printf("Cliente cadastrado com sucesso!\n");
}

void alterarCliente(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarClientes();
    int codigo = lerInt("\nCodigo do cliente: ", 1, 1000000);
    int i = buscarCliente(codigo);

    if (i < 0) {
        printf("Cliente nao encontrado.\n");
        return;
    }

    lerString("Novo nome: ", clientes[i].nome, sizeof(clientes[i].nome));
    lerTelefone("Novo telefone: ", clientes[i].telefone, sizeof(clientes[i].telefone));
    if (!salvarDados()) return;
    printf("Cliente alterado com sucesso!\n");
}

void excluirCliente(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarClientes();
    int codigo = lerInt("\nCodigo do cliente: ", 1, 1000000);
    int i = buscarCliente(codigo);

    if (i < 0) {
        printf("Cliente nao encontrado.\n");
        return;
    }
    if (clientePossuiAgendamento(codigo)) {
        printf("Exclusao bloqueada: cliente possui agendamentos no historico.\n");
        return;
    }

    for (int j = i; j < qtdClientes - 1; j++) {
        clientes[j] = clientes[j + 1];
    }

    qtdClientes--;
    if (!salvarDados()) return;
    printf("Cliente removido do cadastro.\n");
}

void cadastrarBarbeiro(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    if (qtdBarbeiros >= MAX_BARBEIROS) {
        printf("Limite de barbeiros atingido.\n");
        return;
    }

    Barbeiro *b = &barbeiros[qtdBarbeiros];
    b->codigo = proximoCodigoBarbeiro();
    if (b->codigo >= 1000000) { puts("Limite de codigos atingido."); return; }

    printf("\n========== CADASTRO DE BARBEIRO ==========\n");
    printf("Codigo gerado: %d\n", b->codigo);
    lerString("Nome: ", b->nome, sizeof(b->nome));
    lerString("Especialidade: ", b->especialidade, sizeof(b->especialidade));

    qtdBarbeiros++;
    if (!salvarDados()) return;
    printf("Barbeiro cadastrado com sucesso!\n");
}

void alterarBarbeiro(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarBarbeiros();
    int codigo = lerInt("\nCodigo do barbeiro: ", 1, 1000000);
    int i = buscarBarbeiro(codigo);

    if (i < 0) {
        printf("Barbeiro nao encontrado.\n");
        return;
    }

    lerString("Novo nome: ", barbeiros[i].nome, sizeof(barbeiros[i].nome));
    lerString("Nova especialidade: ", barbeiros[i].especialidade, sizeof(barbeiros[i].especialidade));
    if (!salvarDados()) return;
    printf("Barbeiro alterado com sucesso!\n");
}

void excluirBarbeiro(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarBarbeiros();
    int codigo = lerInt("\nCodigo do barbeiro: ", 1, 1000000);
    int i = buscarBarbeiro(codigo);

    if (i < 0) {
        printf("Barbeiro nao encontrado.\n");
        return;
    }

    if (barbeiroPossuiAgendamento(codigo)) {
        printf("Exclusao bloqueada: barbeiro possui agendamentos no historico.\n");
        return;
    }

    for (int j = i; j < qtdBarbeiros - 1; j++) {
        barbeiros[j] = barbeiros[j + 1];
    }

    qtdBarbeiros--;
    if (!salvarDados()) return;
    printf("Barbeiro removido do cadastro.\n");
}

void cadastrarServico(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    if (qtdServicos >= MAX_SERVICOS) {
        printf("Limite de servicos atingido.\n");
        return;
    }

    Servico *s = &servicos[qtdServicos];
    s->codigo = proximoCodigoServico();
    if (s->codigo >= 1000000) { puts("Limite de codigos atingido."); return; }

    printf("\n========== CADASTRO DE SERVICO ==========\n");
    printf("Codigo gerado: %d\n", s->codigo);
    lerString("Nome do servico: ", s->nome, sizeof(s->nome));
    s->precoCentavos = lerCentavos("Preco: R$ ");
    s->duracao = lerInt("Duracao (minutos): ", 1, 1440);

    qtdServicos++;
    if (!salvarDados()) return;
    printf("Servico cadastrado com sucesso!\n");
}

void alterarServico(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarServicos();
    int codigo = lerInt("\nCodigo do servico: ", 1, 1000000);
    int i = buscarServico(codigo);

    if (i < 0) {
        printf("Servico nao encontrado.\n");
        return;
    }
    Servico atualizado = servicos[i];
    lerString("Novo nome: ", atualizado.nome, sizeof(atualizado.nome));
    atualizado.precoCentavos = lerCentavos("Novo preco: R$ ");
    atualizado.duracao = lerInt("Nova duracao (minutos): ", 1, 1440);
    if (atualizado.duracao != servicos[i].duracao && servicoPossuiAgendamento(codigo)) {
        printf("Alteracao bloqueada: servico possui agendamentos com esta duracao.\n");
        printf("Cadastre outro servico para usar uma duracao diferente. Nenhum dado foi alterado.\n");
        return;
    }
    servicos[i] = atualizado;
    if (!salvarDados()) return;
    printf("Servico alterado com sucesso!\n");
}

void excluirServico(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarServicos();
    int codigo = lerInt("\nCodigo do servico: ", 1, 1000000);
    int i = buscarServico(codigo);

    if (i < 0) {
        printf("Servico nao encontrado.\n");
        return;
    }
    if (servicoPossuiAgendamento(codigo)) {
        printf("Exclusao bloqueada: servico possui agendamentos no historico.\n");
        return;
    }

    for (int j = i; j < qtdServicos - 1; j++) {
        servicos[j] = servicos[j + 1];
    }

    qtdServicos--;
    if (!salvarDados()) return;
    printf("Servico removido do cadastro.\n");
}

/* funcoes de agendamento */

/* Verifica conflitos de horario do cliente ou barbeiro. */
int existeConflito(int indiceIgnorar, int codigoCliente, int codigoBarbeiro,
                   int codigoServico, const char *data, const char *hora) {
    long long novoInicio = dataHoraParaMinutos(data, hora);
    int servicoIndex = buscarServico(codigoServico);
    int novaDuracao = servicoIndex >= 0 ? servicos[servicoIndex].duracao : 0;
    long long novoFim = novoInicio + novaDuracao;

    for (int i = 0; i < qtdAgendamentos; i++) {
        if (i == indiceIgnorar) continue;
        if (agendamentos[i].status == 3) continue;
        long long outroInicio = dataHoraParaMinutos(agendamentos[i].data, agendamentos[i].horario);
        int outroServico = buscarServico(agendamentos[i].codigoServico);
        int outraDuracao = outroServico >= 0 ? servicos[outroServico].duracao : 0;
        long long outroFim = outroInicio + outraDuracao;

        /* Conflito de horario do mesmo barbeiro */
        if (agendamentos[i].codigoBarbeiro == codigoBarbeiro &&
            novoInicio < outroFim && outroInicio < novoFim) {
            return 1;
        }
        if (agendamentos[i].codigoCliente == codigoCliente &&
            novoInicio < outroFim && outroInicio < novoFim) {
            return 2;
        }
    }

    return 0;
}

void cadastrarAgendamento(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    if (qtdAgendamentos >= MAX_AGENDAMENTOS) {
        printf("Limite de agendamentos atingido.\n");
        return;
    }

    if (qtdClientes == 0) {
        printf("Cadastre pelo menos um cliente antes de agendar.\n");
        return;
    }
    if (qtdBarbeiros == 0) {
        printf("Cadastre pelo menos um barbeiro antes de agendar.\n");
        return;
    }
    if (qtdServicos == 0) {
        printf("Cadastre pelo menos um servico antes de agendar.\n");
        return;
    }

    printf("\n========== NOVO AGENDAMENTO ==========\n");
    listarClientes();
    int codigoCliente = lerInt("Codigo do cliente: ", 1, 1000000);
    if (buscarCliente(codigoCliente) < 0) {
        printf("Cliente nao encontrado.\n");
        return;
    }

    listarBarbeiros();
    int codigoBarbeiro = lerInt("Codigo do barbeiro: ", 1, 1000000);
    if (buscarBarbeiro(codigoBarbeiro) < 0) {
        printf("Barbeiro nao encontrado.\n");
        return;
    }

    listarServicos();
    int codigoServico = lerInt("Codigo do servico: ", 1, 1000000);
    int is = buscarServico(codigoServico);
    if (is < 0) {
        printf("Servico nao encontrado.\n");
        return;
    }

    Agendamento *a = &agendamentos[qtdAgendamentos];
    a->codigo = proximoCodigoAgendamento();
    if (a->codigo >= 1000000) { puts("Limite de codigos atingido."); return; }
    a->codigoCliente = codigoCliente;
    a->codigoBarbeiro = codigoBarbeiro;
    a->codigoServico = codigoServico;

    lerData(a->data);
    lerHora(a->horario);
    if (!validarReserva(a->data, a->horario, servicos[is].duracao)) return;

    int conflito = existeConflito(-1, codigoCliente, codigoBarbeiro, codigoServico, a->data, a->horario);

    if (conflito == 1) {
        printf("Horario indisponivel: o barbeiro ja possui atendimento nesse intervalo.\n");
        return;
    }

    if (conflito == 2) {
        printf("Horario indisponivel: o cliente ja possui atendimento nesse intervalo.\n");
        return;
    }

    a->status = 1;
    a->formaPagamento = 0;
    a->valorCentavos = servicos[is].precoCentavos;

    printf("Servico: %s | Valor: R$ %.2f | Duracao: %d min\n",
           servicos[is].nome, servicos[is].precoCentavos / 100.0, servicos[is].duracao);

    int adicionarObservacao = lerInt("Deseja adicionar uma observacao? (1-Sim / 2-Nao): ", 1, 2);

    if (adicionarObservacao == 1) {
        lerString("Observacao: ", a->observacao, sizeof(a->observacao));
    } else {
        a->observacao[0] = '\0';
    }

    qtdAgendamentos++;
    if (!salvarDados()) return;
    printf("Agendamento %d criado com sucesso!\n", a->codigo);
}

void alterarAgendamento(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarAgendamentos();
    int codigo = lerInt("\nCodigo do agendamento: ", 1, 1000000);
    int i = buscarAgendamento(codigo);
    if (i < 0) {
        printf("Agendamento nao encontrado.\n");
        return;
    }
    if (agendamentos[i].status != 1) {
        printf("Somente agendamentos em aberto podem ser alterados.\n");
        return;
    }

    Agendamento atualizado = agendamentos[i];
    printf("1 - Data\n2 - Horario\n3 - Cliente\n4 - Barbeiro\n");
    printf("5 - Servico\n6 - Observacao\n0 - Voltar\n");
    int campo = lerInt("Campo a alterar: ", 0, 6);
    if (campo == 0) return;
    switch (campo) {
        case 1: lerData(atualizado.data); break;
        case 2: lerHora(atualizado.horario); break;
        case 3:
            listarClientes();
            atualizado.codigoCliente = lerInt("Novo cliente: ", 1, 1000000);
            if (buscarCliente(atualizado.codigoCliente) < 0) {
                printf("Cliente nao encontrado.\n");
                return;
            }
            break;
        case 4:
            listarBarbeiros();
            atualizado.codigoBarbeiro = lerInt("Novo barbeiro: ", 1, 1000000);
            if (buscarBarbeiro(atualizado.codigoBarbeiro) < 0) {
                printf("Barbeiro nao encontrado.\n");
                return;
            }
            break;
        case 5: {
            listarServicos();
            atualizado.codigoServico = lerInt("Novo servico: ", 1, 1000000);
            int is = buscarServico(atualizado.codigoServico);
            if (is < 0) {
                printf("Servico nao encontrado.\n");
                return;
            }
            if (atualizado.codigoServico != agendamentos[i].codigoServico)
                atualizado.valorCentavos = servicos[is].precoCentavos;
            break;
        }
        case 6:
            if (lerInt("1 - Informar observacao / 2 - Limpar: ", 1, 2) == 1)
                lerString("Nova observacao: ", atualizado.observacao,
                          sizeof(atualizado.observacao));
            else atualizado.observacao[0] = '\0';
            break;
    }
    if (campo != 6) {
    int is = buscarServico(atualizado.codigoServico);
    if (is < 0 || !validarReserva(atualizado.data, atualizado.horario,
                                  servicos[is].duracao)) return;
    int conflito = existeConflito(i, atualizado.codigoCliente,
                                 atualizado.codigoBarbeiro, atualizado.codigoServico,
                                 atualizado.data, atualizado.horario);
    if (conflito != 0) {
        printf("Novo horario indisponivel para o %s. Reserva anterior preservada.\n",
               conflito == 1 ? "barbeiro" : "cliente");
        return;
    }
    }
    agendamentos[i] = atualizado;
    if (!salvarDados()) return;
    printf("Agendamento alterado com sucesso!\n");
}

void cancelarAgendamento(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarAgendamentos();
    int codigo = lerInt("\nCodigo do agendamento: ", 1, 1000000);
    int i = buscarAgendamento(codigo);

    if (i < 0) {
        printf("Agendamento nao encontrado.\n");
        return;
    }

    if (agendamentos[i].status != 1) {
        printf("Somente agendamentos em aberto podem ser cancelados.\n");
        return;
    }

    agendamentos[i].status = 3;
    agendamentos[i].formaPagamento = 0;
    if (!salvarDados()) return;
    printf("Agendamento cancelado.\n");
}

/* funcoes de pagamento */

void finalizarAtendimento(void) {
    if (somenteLeitura) { puts("Alteracoes bloqueadas por erro de arquivo."); return; }
    listarAgendamentos();
    int codigo = lerInt("\nCodigo do agendamento a finalizar: ", 1, 1000000);
    int i = buscarAgendamento(codigo);

    if (i < 0) {
        printf("Agendamento nao encontrado.\n");
        return;
    }

    if (agendamentos[i].status != 1) {
        printf("Esse agendamento nao esta em aberto.\n");
        return;
    }

    if (dataHoraParaMinutos(agendamentos[i].data, agendamentos[i].horario)
        > agoraEmMinutos()) {
        printf("Finalizacao recusada: o horario agendado ainda nao ocorreu.\n");
        return;
    }

    mostrarAgendamentoIndice(i);

    printf("\nForma de pagamento:\n");
    printf("1 - Dinheiro\n");
    printf("2 - PIX\n");
    printf("3 - Debito\n");
    printf("4 - Credito\n");

    int forma = lerInt("Escolha: ", 1, 4);

    agendamentos[i].formaPagamento = forma;
    agendamentos[i].status = 2;

    if (!salvarDados()) return;

    printf("\nAtendimento finalizado com sucesso.\n");
    printf("Valor recebido: R$ %.2f\n", agendamentos[i].valorCentavos / 100.0);
    printf("Pagamento: %s\n", textoPagamento(forma));
}

/* Relatorios de atendimentos. */

void montarMatrizFaturamento(long long totais[MAX_BARBEIROS][4]) {
    for (int i = 0; i < MAX_BARBEIROS; i++)
        for (int j = 0; j < 4; j++) totais[i][j] = 0;
    for (int i = 0; i < qtdAgendamentos; i++) {
        Agendamento *a = &agendamentos[i];
        int b = buscarBarbeiro(a->codigoBarbeiro);
        if (a->status == 2 && b >= 0 && a->formaPagamento >= 1 && a->formaPagamento <= 4)
            totais[b][a->formaPagamento - 1] += a->valorCentavos;
    }
}

void relatorioMatriz(void) {
    long long totais[MAX_BARBEIROS][4];
    montarMatrizFaturamento(totais);
    puts("\nFaturamento por barbeiro e forma de pagamento (R$):");
    for (int i = 0; i < qtdBarbeiros; i++) {
        printf("%s\n", barbeiros[i].nome);
        for (int j = 0; j < 4; j++)
            printf("  %s: %.2f\n", textoPagamento(j + 1), totais[i][j] / 100.0);
    }
}

void relatorioGeral(void) {
    int agendados = 0;
    int concluidos = 0;
    int cancelados = 0;
    long long faturamento = 0;

    long long porForma[5] = {0};

    for (int i = 0; i < qtdAgendamentos; i++) {
        if (agendamentos[i].status == 1) agendados++;
        else if (agendamentos[i].status == 2) {
            concluidos++;
            faturamento += agendamentos[i].valorCentavos;
            if (agendamentos[i].formaPagamento >= 1 && agendamentos[i].formaPagamento <= 4) {
                porForma[agendamentos[i].formaPagamento] += agendamentos[i].valorCentavos;
            }
        } else if (agendamentos[i].status == 3) {
            cancelados++;
        }
    }

    printf("\n========== RELATORIO GERAL ==========\n");
    printf("Agendados:              %d\n", agendados);
    printf("Atendimentos concluidos:%d\n", concluidos);
    printf("Cancelados:             %d\n", cancelados);
    printf("-------------------------------------\n");
    printf("Faturamento:            R$ %.2f\n", faturamento / 100.0);
    printf("\nFaturamento por forma de pagamento:\n");
    printf("Dinheiro:               R$ %.2f\n", porForma[1] / 100.0);
    printf("PIX:                    R$ %.2f\n", porForma[2] / 100.0);
    printf("Debito:                 R$ %.2f\n", porForma[3] / 100.0);
    printf("Credito:                R$ %.2f\n", porForma[4] / 100.0);
    printf("Total de atendimentos:  %d\n", concluidos);
    relatorioMatriz();
}

void relatorioPorData(void) {
    char data[11];
    int encontrados = 0;
    long long faturamento = 0;

    lerData(data);

    printf("\n========== RELATORIO DO DIA %s ==========\n", data);

    for (int i = 0; i < qtdAgendamentos; i++) {
        if (strcmp(agendamentos[i].data, data) != 0) continue;
        encontrados++;
        mostrarAgendamentoIndice(i);
        if (agendamentos[i].status == 2) {
            faturamento += agendamentos[i].valorCentavos;
        }
    }

    if (!encontrados) {
        printf("Nenhum agendamento nesta data.\n");
    } else {
        printf("\nFaturamento do dia (concluidos): R$ %.2f\n", faturamento / 100.0);
    }
}

void relatorioPorBarbeiro(void) {
    listarBarbeiros();
    int codigo = lerInt("\nCodigo do barbeiro: ", 1, 1000000);
    int ib = buscarBarbeiro(codigo);

    if (ib < 0) {
        printf("Barbeiro nao encontrado.\n");
        return;
    }

    int concluidos = 0;
    int agendados = 0;
    int cancelados = 0;
    long long faturamento = 0;

    printf("\n========== RELATORIO DO BARBEIRO %s ==========\n", barbeiros[ib].nome);

    for (int i = 0; i < qtdAgendamentos; i++) {
        if (agendamentos[i].codigoBarbeiro != codigo) continue;

        if (agendamentos[i].status == 1) agendados++;
        else if (agendamentos[i].status == 2) {
            concluidos++;
            faturamento += agendamentos[i].valorCentavos;
        } else if (agendamentos[i].status == 3) {
            cancelados++;
        }
    }

    printf("Agendados: %d\n", agendados);
    printf("Concluidos: %d\n", concluidos);
    printf("Cancelados: %d\n", cancelados);
    printf("Faturamento gerado: R$ %.2f\n", faturamento / 100.0);
}

void relatorioPorServico(void) {
    listarServicos();
    int codigo = lerInt("\nCodigo do servico: ", 1, 1000000);
    int is = buscarServico(codigo);

    if (is < 0) {
        printf("Servico nao encontrado.\n");
        return;
    }

    int agendados = 0;
    int concluidos = 0;
    int cancelados = 0;
    long long faturamento = 0;

    printf("\n========== RELATORIO DO SERVICO %s ==========\n", servicos[is].nome);

    for (int i = 0; i < qtdAgendamentos; i++) {
        if (agendamentos[i].codigoServico != codigo) continue;

        if (agendamentos[i].status == 1) agendados++;
        else if (agendamentos[i].status == 2) {
            concluidos++;
            faturamento += agendamentos[i].valorCentavos;
        } else if (agendamentos[i].status == 3) {
            cancelados++;
        }
    }

    printf("Agendados: %d\n", agendados);
    printf("Concluidos: %d\n", concluidos);
    printf("Cancelados: %d\n", cancelados);
    printf("Faturamento: R$ %.2f\n", faturamento / 100.0);
}

/* Funcoes dos menus. */

void menuClientes(void) {
    int opcao;

    do {
        limparTela();
        printf("========== CLIENTES ==========\n");
        printf("1 - Cadastrar cliente\n");
        printf("2 - Listar clientes\n");
        printf("3 - Alterar cliente\n");
        printf("4 - Excluir cliente\n");
        printf("0 - Voltar\n");

        opcao = lerInt("Escolha: ", 0, 4);

        limparTela();

        switch (opcao) {
            case 1: cadastrarCliente(); break;
            case 2: listarClientes(); break;
            case 3: alterarCliente(); break;
            case 4: excluirCliente(); break;
        }

        if (opcao != 0) pausar();
    } while (opcao != 0);
}

void menuBarbeiros(void) {
    int opcao;

    do {
        limparTela();
        printf("========== BARBEIROS ==========\n");
        printf("1 - Cadastrar barbeiro\n");
        printf("2 - Listar barbeiros\n");
        printf("3 - Alterar barbeiro\n");
        printf("4 - Excluir barbeiro\n");
        printf("0 - Voltar\n");

        opcao = lerInt("Escolha: ", 0, 4);

        limparTela();

        switch (opcao) {
            case 1: cadastrarBarbeiro(); break;
            case 2: listarBarbeiros(); break;
            case 3: alterarBarbeiro(); break;
            case 4: excluirBarbeiro(); break;
        }

        if (opcao != 0) pausar();
    } while (opcao != 0);
}

void menuServicos(void) {
    int opcao;

    do {
        limparTela();
        printf("========== SERVICOS ==========\n");
        printf("1 - Cadastrar servico\n");
        printf("2 - Listar servicos\n");
        printf("3 - Alterar servico\n");
        printf("4 - Excluir servico\n");
        printf("0 - Voltar\n");

        opcao = lerInt("Escolha: ", 0, 4);

        limparTela();

        switch (opcao) {
            case 1: cadastrarServico(); break;
            case 2: listarServicos(); break;
            case 3: alterarServico(); break;
            case 4: excluirServico(); break;
        }

        if (opcao != 0) pausar();
    } while (opcao != 0);
}

void menuAgendamentos(void) {
    int opcao;

    do {
        limparTela();
        printf("========== AGENDAMENTOS ==========\n");
        printf("1 - Novo agendamento\n");
        printf("2 - Listar agendamentos\n");
        printf("3 - Alterar agendamento\n");
        printf("4 - Cancelar agendamento\n");
        printf("0 - Voltar\n");

        opcao = lerInt("Escolha: ", 0, 4);

        limparTela();

        switch (opcao) {
            case 1: cadastrarAgendamento(); break;
            case 2: listarAgendamentos(); break;
            case 3: alterarAgendamento(); break;
            case 4: cancelarAgendamento(); break;
        }

        if (opcao != 0) pausar();
    } while (opcao != 0);
}

void menuRelatorios(void) {
    int opcao;

    do {
        limparTela();
        printf("========== RELATORIOS ==========\n");
        printf("1 - Relatorio geral\n");
        printf("2 - Relatorio por data\n");
        printf("3 - Relatorio por barbeiro\n");
        printf("4 - Relatorio por servico\n");
        printf("0 - Voltar\n");

        opcao = lerInt("Escolha: ", 0, 4);

        limparTela();

        switch (opcao) {
            case 1: relatorioGeral(); break;
            case 2: relatorioPorData(); break;
            case 3: relatorioPorBarbeiro(); break;
            case 4: relatorioPorServico(); break;
        }

        if (opcao != 0) pausar();
    } while (opcao != 0);
}

/* Inicializacao e menu principal. */

int main(void) {
    setlocale(LC_ALL, "Portuguese");
    setlocale(LC_NUMERIC, "C");
    if (!carregarDados()) return EXIT_FAILURE;
    if (somenteLeitura) {
        printf("Inicializacao interrompida. Verifique os arquivos informados; nenhum foi alterado.\n");
        return EXIT_FAILURE;
    }

    int opcao;

    do {
        limparTela();
        printf("============================================\n");
        printf("           SISTEMA DA BARBEARIA             \n");
        printf("============================================\n");
        printf("1 - Clientes\n");
        printf("2 - Barbeiros\n");
        printf("3 - Servicos\n");
        printf("4 - Agendamentos\n");
        printf("5 - Finalizar atendimento / Pagamento\n");
        printf("6 - Relatorios\n");
        printf("0 - Sair\n");
        printf("============================================\n");

        opcao = lerInt("Escolha: ", 0, 6);

        limparTela();

        switch (opcao) {
            case 1: menuClientes(); break;
            case 2: menuBarbeiros(); break;
            case 3: menuServicos(); break;
            case 4: menuAgendamentos(); break;
            case 5: finalizarAtendimento(); pausar(); break;
            case 6: menuRelatorios(); break;
            case 0:
                if (!salvarDados()) return EXIT_FAILURE;
                printf("Dados salvos. Programa encerrado.\n");
                break;
        }

    } while (opcao != 0);

    return 0;
}
