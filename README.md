# Sistema de Agendamentos para Barbearia em C

Projeto em grupo do segundo semestre de Análise e Desenvolvimento de Sistemas da Universidade Paulista (UNIP), desenvolvido para o PIM II. A aplicação roda no terminal e permite à recepção acompanhar um atendimento desde a reserva até o registro do pagamento.

## Funcionalidades

- Cadastro de clientes, barbeiros e serviços com preço e duração.
- Agendamento, remarcação e cancelamento de horários.
- Verificação de conflitos de horário tanto para o barbeiro quanto para o cliente, considerando a duração do serviço.
- Registro da forma de pagamento ao concluir um atendimento.
- Relatórios por data, barbeiro e serviço, com faturamento dos atendimentos concluídos.

## Como executar

Na pasta do repositório, use o GCC com suporte a C11.

**Linux (incluindo CachyOS)**

    gcc -std=c11 -Wall -Wextra -Wpedantic src/barbearia.c -o barbearia
    ./barbearia

**Windows com GCC (MinGW-w64) e PowerShell**

    gcc -std=c11 -Wall -Wextra -Wpedantic src/barbearia.c -o barbearia.exe
    .\barbearia.exe

## Experimente no terminal

1. Cadastre um cliente, um barbeiro e um serviço de 30 minutos, como um corte de cabelo.
2. Crie um agendamento para um dia futuro, de terça a sábado, às 10:00. Digite a data no formato `DD-MM-AAAA`.
3. Tente marcar outro corte com o mesmo barbeiro às 10:15 do mesmo dia. O sistema identifica a sobreposição.
4. Encerre o programa e abra-o novamente na mesma pasta para consultar a reserva salva.

O sistema armazena a agenda em quatro arquivos locais (`clientes.dat`, `barbeiros.dat`, `servicos.dat` e `agendamentos.dat`) na pasta de execução. Para começar com uma agenda vazia, execute o programa em uma pasta nova.
