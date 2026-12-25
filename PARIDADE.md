# DevRunnerc — comparação com o DevRunner Electron

## Como retomar

Projeto atual em C:\d\p\devrunner-c, referência em C:\d\p\devrunner. Commit inicial do C++ na main: 38c09c1. Consultar o código atual do frontend Angular, do backend Java e do Electron quando houver divergência com as especificações. O documento PLANEJAMENTO.md descreve as fases originais.

A comparação inicial foi estática. Presente significa que há implementação. Parcial indica diferença conhecida. Implementado indica alteração em C++ ainda pendente de comparação manual. Atualizar esta tabela e o ponto de retomada a cada entrega.

## Ponto de retomada

1. Maven — testado e aceito pelo usuário.
2. npm — testado e aceito pelo usuário. Aviso C4701 corrigido em src/terminal.h.
3. Histórico e resumo na barra de status — aceitos pelo usuário. Histórico registrado no commit b040660.
4. Navegação — barra de status registrada em 8c416d6, coleções em 8310750, abas em 41ec5c0 e configurações em b1b487a.
5. Distribuição — instalador por usuário registrado em 0773a70. Validar instalação e desinstalação sem privilégios administrativos, preservando os dados. Atualizador compilado em pacote local 0.1.1. Para validar, instalar esse pacote e usar uma release estável superior com DevRunnerc-X.Y.Z-setup.exe e digest SHA-256 no GitHub oficial. Conferir aviso, cancelamento, bloqueio durante execução, abertura do instalador e reinício. A release pública 0.1.1 inclui apenas o portátil.

6. Terminal — progresso e cursor relativo registrados em b1a2e0b. Posicionamento absoluto, restauração do cursor e limpeza da tela aceitos pelo usuário.

7. Backup — validação v1 registrada em 792cc91. Interoperabilidade confirmada nos dois sentidos com o backend Java do Electron e a classe Banco do Qt em perfis descartáveis. Correção local de dataCadastro compilada. Próximo passo: validar a distribuição em conta Windows comum e a atualização entre versões.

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
| Terminal | Aceito | Retorno de carro, retrocesso, posição absoluta e relativa, salvar e restaurar cursor, limpeza da área visível e do histórico de rolagem. |
| Histórico | Aceito | Exclusão individual e limpeza por projeto com confirmação, preservação de execuções ativas e segundo clique para voltar ao vivo. |
| Barra de status | Aceito | Contagem e tamanho conforme logsNaBarraStatus. Alerta acima de 500 execuções ou 200 MB por projeto. |
| Configurações | Aceito | Edição com aba aberta, seleção de pastas e settings.xml por diálogo. Pasta do projeto Java ou Angular bloqueada durante execução. |
| Backup | Validado | JSON v1 nos dois sentidos com projetos Java, Angular e BAT, opções Maven e npm, coleção vazia e recolhida. Comparadas configurações e coleções após ida e volta. Aviso visual de pastas ausentes pendente. |
| Distribuição | Implementado | gerar-instalador.bat gera portátil e instalador em out. Requer NSIS 3 no PATH ou em out/nsis. Instala em %LOCALAPPDATA%\Programs\DevRunnerc e registra a desinstalação em HKCU. |
| Atualizações | Parcial | Edição instalada registrada no Windows baixa o setup oficial e confere tamanho e SHA-256. O usuário confirma e conclui no instalador. Portátil e fontes alternativas usam o navegador. Pendente validação com duas versões reais. |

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
