# DevRunnerc — comparação com o DevRunner Electron

## Como retomar

Projeto atual em C:\d\p\devrunner-c, referência em C:\d\p\devrunner. Commit inicial do C++ na main: 38c09c1. Consultar o código atual do frontend Angular, do backend Java e do Electron quando houver divergência com as especificações. O documento PLANEJAMENTO.md descreve as fases originais.

A comparação inicial foi estática. Presente significa que há implementação. Parcial indica diferença conhecida. Implementado indica alteração em C++ ainda pendente de comparação manual. Atualizar esta tabela e o ponto de retomada a cada entrega.

## Ponto de retomada

1. Maven — testado e aceito pelo usuário.
2. npm — testado e aceito pelo usuário. O compilador emitiu o aviso C4701 em src/terminal.h sobre a variável valido.
3. Histórico e resumo na barra de status — aceitos pelo usuário. Histórico registrado no commit b040660.
4. Navegação — barra de status registrada em 8c416d6, coleções em 8310750, abas em 41ec5c0 e configurações em b1b487a.
5. Distribuição — instalador por usuário gerado localmente. Validar em conta comum do Windows: instalar, iniciar pelo menu Iniciar, fechar, reinstalar, conferir dados e desinstalar. Confirmar a preservação de %APPDATA%\DevRunner-C e a remoção dos atalhos. A release pública v0.1.1 contém apenas o portátil. Próximo passo: atualização automática da edição instalada.

## Matriz funcional

| Área | Estado | Comparação e critério para concluir |
|---|---|---|
| Cadastro | Presente | Detectar pom.xml, package.json e BAT. Escolher entre manifestos quando ambos existirem. |
| Collections e projetos | Aceito | Reordenação por arraste e por menu, movimentação entre coleções e persistência do estado recolhido. |
| Abas | Aceito | Reordenação por arraste, fechamento pelo botão do meio com confirmação para processos ativos e lista de abas abertas com indicação da aba atual. |
| Spring Boot e JAR | Presente | Executar spring-boot:run e JAR de target com JDK e opções de JVM configuráveis. |
| Maven | Aceito | Painel com nove fases, Pular testes, prévia dos argumentos, persistência por projeto e acesso independente ao JAR. |
| Scripts npm | Presente | Escolher script e informar porta opcional. |
| Etapas npm | Aceito | Seleção e persistência das etapas, maxsockets e porta no painel, versão opcional do serve global. |
| BAT | Presente | Selecionar arquivo e informar argumentos com espaços entre aspas. |
| Processos | Presente | Uma execução por projeto, paralelismo entre projetos, parada dos filhos e confirmação ao fechar aba ou aplicativo. |
| Terminal | Parcial | Cores ANSI disponíveis. Comparar retorno de carro, progresso e comandos de cursor com o terminal do Electron. |
| Histórico | Aceito | Exclusão individual e limpeza por projeto com confirmação, preservação de execuções ativas e segundo clique para voltar ao vivo. |
| Barra de status | Aceito | Contagem e tamanho conforme logsNaBarraStatus. Alerta acima de 500 execuções ou 200 MB por projeto. |
| Configurações | Aceito | Edição com aba aberta, seleção de pastas e settings.xml por diálogo. Pasta do projeto Java ou Angular bloqueada durante execução. |
| Backup | Presente | Validar importação e exportação JSON v1 entre os aplicativos com dados de teste. A restauração substitui cadastros e remove o histórico local. |
| Distribuição | Implementado | gerar-instalador.bat gera portátil e instalador em out. Requer NSIS 3 no PATH ou em out/nsis. Instala em %LOCALAPPDATA%\Programs\DevRunnerc e registra a desinstalação em HKCU. |
| Atualizações | Parcial | Sobre, consulta manual e ao abrir, aviso na barra e download pelo navegador. Cada edição procura seu pacote na release estável com o sufixo -portable.exe ou -setup.exe. Pendente atualização automática da edição instalada. |

## Roteiro de aceite do npm

- Marcar Serve antes de Build. Fechar e reabrir o projeto e confirmar a seleção. Verificar que outro projeto tem opções independentes.
- Executar Build e Serve com uma única saída em dist. Conferir a ordem, os logs separados e o uso da porta indicada. Marcar Install para incluir a instalação antes do build e conferir maxsockets.
- Forçar uma falha de build em projeto de teste e depois cancelar um build com Parar. Em ambos os casos, Serve deve ficar sem iniciar.
- Com Serve isolado, conferir o aviso sem index.html e a escolha quando houver várias pastas. Sem etapas marcadas, o botão de execução deve ficar desabilitado.
- Conferir a confirmação de instalação global com versão vazia (latest) e explícita. Cancelar antes de instalar. Alternar entre Ações e npm e confirmar que o script e sua porta são independentes.

## Roteiro de aceite do Maven

- Em dois projetos Java, selecionar fases diferentes, mudar de aba e reabrir o aplicativo. Conferir que cada projeto recupera suas opções.
- Marcar package antes de clean. A prévia e a execução devem mostrar clean package. Alternar Pular testes e conferir -DskipTests.
- Desmarcar todas as fases. Bloquear a execução das fases e manter Executar JAR disponível quando o projeto estiver parado.
- Executar, parar e retornar ao histórico. Confirmar que uma segunda execução simultânea no projeto fica bloqueada e que spring-boot:run mantém o funcionamento.
- Usar uma compilação Release por entrega. Registrar o resultado e distinguir compilação de validação manual.
