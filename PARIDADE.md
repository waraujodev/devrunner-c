# DevRunnerc — comparação com o DevRunner Electron

## Como retomar

Projeto atual em C:\d\p\devrunner-c, referência em C:\d\p\devrunner. Commit inicial do C++ na main: 38c09c1. Consultar o código atual do frontend Angular, do backend Java e do Electron quando houver divergência com as especificações. O documento PLANEJAMENTO.md descreve as fases originais.

A comparação inicial foi estática. Presente significa que há implementação. Parcial indica diferença conhecida. Implementado indica alteração em C++ ainda pendente de comparação manual. Atualizar esta tabela e o ponto de retomada a cada entrega.

## Ponto de retomada

1. Maven — testado e aceito pelo usuário.
2. npm — testado e aceito pelo usuário. O compilador emitiu o aviso C4701 em src/terminal.h sobre a variável valido.
3. Histórico — excluir uma execução, limpar por projeto e alternar entre histórico e ao vivo. Depois completar o resumo na barra de status.
4. Navegação e configurações — seguir a matriz. Deixar atualização e distribuição para depois dos fluxos locais.

## Matriz funcional

| Área | Estado | Comparação e critério para concluir |
|---|---|---|
| Cadastro | Presente | Detectar pom.xml, package.json e BAT. Escolher entre manifestos quando ambos existirem. |
| Collections e projetos | Parcial | Subir, descer e mover por menu já existem. Permitir arrastar para mover e reordenar. Salvar o estado recolhido ao fechar e reabrir. |
| Abas | Parcial | Abrir e fechar já funcionam. Implementar arraste, botão do meio e lista de abas abertas. Preservar confirmação com comando ativo. |
| Spring Boot e JAR | Presente | Executar spring-boot:run e JAR de target com JDK e opções de JVM configuráveis. |
| Maven | Aceito | Painel com nove fases, Pular testes, prévia dos argumentos, persistência por projeto e acesso independente ao JAR. |
| Scripts npm | Presente | Escolher script e informar porta opcional. |
| Etapas npm | Aceito | Seleção e persistência das etapas, maxsockets e porta no painel, versão opcional do serve global. |
| BAT | Presente | Selecionar arquivo e informar argumentos com espaços entre aspas. |
| Processos | Presente | Uma execução por projeto, paralelismo entre projetos, parada dos filhos e confirmação ao fechar aba ou aplicativo. |
| Terminal | Parcial | Cores ANSI disponíveis. Comparar retorno de carro, progresso e comandos de cursor com o terminal do Electron. |
| Histórico | Parcial | Consulta e retorno ao vivo disponíveis. Faltam exclusão individual, limpeza por projeto e segundo clique no item para voltar ao vivo. |
| Barra de status | Parcial | Mostrar contagem e tamanho conforme logsNaBarraStatus. Alertar acima de 500 execuções ou 200 MB por projeto. |
| Configurações | Parcial | Permitir editar com a aba aberta e selecionar pastas e settings.xml por diálogo. Preservar prioridade projeto, padrões gerais e ambiente. |
| Backup | Presente | Validar importação e exportação JSON v1 entre os aplicativos com dados de teste. A restauração substitui cadastros e remove o histórico local. |
| Distribuição | Parcial | Portátil único disponível via gerar-portatil.bat. Validar o instalador por usuário. |
| Atualizações | Ausente | Criar Sobre, consultar versão, baixar manualmente no portátil e atualizar a edição instalada. |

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
