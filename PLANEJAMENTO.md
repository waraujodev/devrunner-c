# DevRunnerc em C++ para Windows x64

Referência em C:\d\p\devrunner, revisão e418a7c14d185ac1667d38932c7447cdc76b68f5. Em divergências com docs/specs, seguir o comportamento da aplicação nessa revisão e consultar docs/prd.md e docs/layout.md. Atualizar a tabela ao entregar cada fluxo. Parcial indica código pendente de validação ou funcionalidade incompleta.

## 1. Criar o projeto

Usar MSVC x64, C++20, Qt 6 Widgets, CMake e SQLite. Concentrar a interação na janela, as regras nos serviços e a persistência no repositório. Usar chamadas locais e eventos do Qt. Armazenar banco e logs em %APPDATA%\DevRunner-C, com versão do esquema no SQLite.

No Developer PowerShell do Visual Studio 2022 com Desktop C++, CMake e Qt 6.8 MSVC x64 instalado com QSQLITE, ajustar o prefixo do Qt e executar:

```powershell
cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build build --config Debug
cmake --build build --config Release
```

Aceite integrado: abrir a janela, criar o banco, fechar e reabrir sem erro. Compilação pendente por indisponibilidade das ferramentas no ambiente.

## 2. Fluxo básico

Implementar na ordem cadastro → BAT → motor compartilhado → Spring Boot e scripts npm → histórico. Cada aba controla uma execução e identifica os logs pelo projeto. Gravar início, fim, comando, estado, código de saída e caminho do log. Usar Job Objects para encerrar os filhos.

Aceite manual: cadastrar os três tipos, incluindo pasta com espaços e acentos, argumentos entre aspas e pasta com os dois manifestos. Executar em paralelo, tentar duplicar a execução no mesmo projeto, cancelar fechamento, parar uma árvore de processos e consultar o log depois de reabrir. Simular ferramenta ausente e comando com erro.

## 3. Paridade e distribuição

Completar os painéis e as configurações antes da migração. Importar e exportar backup JSON v1 com configurações, collections e projetos. Validar antes de substituir, impedir restauração durante execução, confirmar perda do histórico e logs locais e substituir registros em transação. Usar cópia do backup original no roteiro e verificar que um JSON inválido preserva os dados.

Gerar instalador por usuário e portátil com bibliotecas Qt, plataforma Windows e QSQLITE. Validar em Windows x64 sem ferramentas de desenvolvimento. Usar um canal de teste para validar atualização ao sair ou reiniciar na instalada e download manual na portátil. Liberar após fechar a tabela.

## Matriz de aceite

| SPEC | Fase | Entrega e critério de aceite | Estado |
|---|---|---|---|
| 01 | 1 | Inicializar SQLite isolado e reabrir com esquema versionado | Parcial |
| 02 | 1, 3 | Abrir janela nativa, garantir instância única e encerrar corretamente | Parcial |
| 03 | 1, 3 | Navegar por collections, abas, painéis laterais e status | Parcial |
| 04 | 3 | Persistir padrões de JDK, Maven, settings e JVM | Parcial |
| 05 | 2, 3 | Detectar tipos, cadastrar, editar, excluir, ordenar e mover projetos e collections | Parcial |
| 06 | 2 | Executar em paralelo por projeto e interromper a árvore inteira | Parcial |
| 07 | 2, 3 | Rodar BAT, Spring, scripts npm, fases Maven com opção de pular testes, JAR, Install, Build e Serve. Avançar apenas após sucesso e instalar serve global | Parcial |
| 08 | 2 | Acompanhar saída ao vivo, limpar a tela e parar o comando | Parcial |
| 09 | 2, 3 | Alternar histórico e saída atual, exibir comando, versão e resumo de logs | Parcial |
| 10 | 3 | Aplicar prioridade projeto → geral → ambiente, limpar logs e restaurar backup v1 | Parcial |
| 11 | 2, 3 | Confirmar fechamento, recuperar execuções interrompidas e preservar dados ao cancelar | Parcial |
| 12 | 3 | Instalar, executar portátil e atualizar ambas as edições | Parcial |

## Pendências da primeira implementação

Para gerar o executável portátil, abra gerar-portatil.bat e informe a versão ou pressione Enter para manter a atual. Pelo terminal, use gerar-portatil.bat 0.1.1. O script grava a versão em versao.txt antes de compilar e gera o arquivo em out. Uma nova compilação da mesma versão substitui o pacote anterior. Requer Visual Studio com MSVC x64, CMake, Ninja e o Qt indicado no preset x64-release.

Ainda falta concluir o instalador por usuário e implementar o canal de atualizações. Faltam também encadeamento npm, resumo dos logs, refinamentos dos painéis e validação de interoperabilidade com o aplicativo original.

Fazer uma verificação por entrega. Corrigir falhas e repetir apenas a verificação afetada. Registrar o resultado antes de considerar cada fase aceita.
