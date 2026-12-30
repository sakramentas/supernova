# Windows CE ainda espera seu Chromium

**Até 30 de dezembro de 2026, não encontrei ninguém que tenha posto um motor de navegador atual e completo, do tipo Chrome, rodando dentro do Windows CE.** A melhor resposta muda conforme a pergunta. Se a página precisa rodar no próprio aparelho, o projeto que entende a web mais moderna é o seu Supernova, com um motor pequeno e incompleto; o motor mais completo que já rodou ali é um WebKit da geração de 2013 e 2014. Se vale rodar em outro computador, um Chrome atual já foi usado a partir de aparelhos com Windows CE, com a tela deles servindo de janela. E o caminho mais promissor para ir além é novo: em vez de construir o Chromium para o Windows CE, carregar uma versão pronta que o próprio Google publica, como um projeto já fez no PlayStation Vita. Isso ainda é hipótese no Windows CE. Ela depende primeiro de uma pergunta pequena sobre o processador, e **a resposta talvez já esteja gravada num carro que rodou o Supernova**.

**Como ler as provas.** Ao lado dos fatos importantes digo de onde vieram: "aberto na fonte" (a página ou o código foi lido), "só em resumo de busca" (ninguém abriu a página), "palavra do autor" (só o próprio projeto testemunha) ou "dedução nossa". **Nenhuma página de documentação da Microsoft e nenhum fórum pôde ser aberto**; tudo o que vem deles é resumo de busca. Nenhum dos programas citados foi executado nesta pesquisa.

## Um navegador é uma corrente de quatro elos

Para comparar os projetos, ajuda separar o navegador em quatro trabalhos. Se um elo falha, os outros não adiantam.

O primeiro é o **TLS**, a parte que abre a conexão segura do `https`. Pense num porteiro que confere documentos. Se o porteiro só conhece documentos antigos, o site nem abre. Durante anos esse foi o muro do Windows CE, e ele caiu: o projeto Hawk mostra numa foto um aparelho com Windows CE .NET 4.1 abrindo a Wikipédia com TLS 1.3, a versão mais nova ([foto do Hawk](https://github.com/stingraze/Hawk/blob/main/sigmarion3-hawk-tls1-3.jpeg), aberta na fonte).

O segundo é o **JavaScript**, a linguagem dos programas que vêm dentro das páginas. Aqui o problema é de dialeto. Em 2015 a linguagem ganhou palavras e formas novas, e muitos sites atuais dependem delas. Um motor antigo não executa "mais ou menos" um programa novo: ele para na primeira palavra desconhecida, como um leitor que fecha o livro inteiro. Isso foi medido no PlayStation Vita. Com um motor do dialeto antigo (Duktape), nenhum programa da página de documentação do Python chegou a ser lido; com o QuickJS, da mesma família do seu, todos rodaram ([VitaSurf](https://github.com/Breezyslasher/VitaSurf/pull/3), aberto na fonte, palavra do autor).

O terceiro é o **layout**: ler o CSS, que descreve a aparência, e decidir onde cada caixa fica. O dialeto também mudou aqui, com grades, variáveis e cores novas.

O quarto quase não aparece nas conversas, mas decide tudo: **a ligação com o sistema**. O motor precisa pedir memória, abrir conexões, desenhar na tela e fazer várias tarefas ao mesmo tempo. Um motor grande faz centenas de pedidos diferentes, e o Windows CE não responde a muitos deles do jeito esperado.

Há ainda uma questão de velocidade. Um motor simples de JavaScript lê cada instrução e a executa na hora, como um intérprete que traduz frase por frase. Um **JIT** traduz o trecho uma vez para a língua do processador e depois só repete o resultado. Num iPad 4, que tem um processador da mesma família de 32 bits (ARMv7), um teste pequeno ficou **8,56 vezes mais rápido com JIT** ([medição](https://github.com/OrchardLinux/packages/issues/130), aberta na fonte). Páginas reais ganham menos, porque esse teste favorece o JIT.

A história do Windows CE se resume a perder um elo de cada vez. O porte oficial do WebKit para o CE teve até JIT ligado por padrão em 2012 ([registro](https://github.com/WebKit/WebKit/commit/267a54957a561f6c7d67059df621e3b66fa04ba0)), mas foi removido em setembro de 2014 ([remoção](https://github.com/WebKit/WebKit/commit/e6d26822c318d1ca51f9d7d9b620ee937ea6a39a)), quando ainda não lia o dialeto de 2015 ([lista de palavras aceitas](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/JavaScriptCore/parser/Keywords.table)). O Chromium nunca entrou: um registro de 2013 apaga restos do código com a frase de que Blink e Chromium não suportam o Windows CE ([registro](https://github.com/chromium/chromium/commit/628ba5a99a1a3b7257a90ecb5ab59d0a0d615ed3)). As três fontes foram abertas.

## Dentro do aparelho, há dois vencedores e nenhum completo

A primeira pergunta é o que está provado rodando no próprio Windows CE. A tabela junta as opções nativas, as remotas e a hipótese do Cobalt, para que todas passem pela mesma régua.

| Opção | Motor e idade | JavaScript | TLS | Onde foi provado | Vivo? | Força da prova |
|---|---|---|---|---|---|---|
| **Supernova 0.7.4** | Peças pequenas e atuais: QuickJS-ng, linkedom, litehtml | Dialeto atual, com módulos; sem JIT | 1.2 | Carro com IHU 3.2 em versões anteriores; **a 0.7.4 só no simulador** | Sim, 27/12/2026 | Documentos e código lidos; palavra do projeto |
| **Positron** | NetSurf 3.11 + Duktape 2.7 | Dialeto antigo e partes do novo; desligado por padrão | 1.2 | Dois aparelhos com Windows Mobile 6.5 | Sim, 30/12/2026 | Aberto na fonte; palavra do autor |
| **Endorphin** (com SfQtWebKit) | WebKit do Qt 5.5.1, geração 2013–2014 | Dialeto antigo (dedução pela idade) | Não confirmado | Windows Embedded Compact 2013 | Beta, versão de janeiro de 2023 | Código do motor aberto; versão só em resumo de busca |
| **Lysview** | WebKit de 2013 que já vem no carro | Nível de 2013 | O que o Qt 5.1 do carro oferecer | Um carro com IHU 3.2 | Sim, 2026 | Aberto na fonte; palavra do autor |
| **Zetakey** (comercial) | WebKit, versão não publicada | Não publicado | 1.2 | CE 5 a 2013, segundo o fabricante | Última versão datada: julho de 2018 | Só em resumo de busca |
| **Internet Explorer do CE 7** | Geração do IE7 | Muito antigo | 1.2 após atualização de 2018 | Componente do próprio sistema | Suporte encerrado em outubro de 2023 | Só em resumo de busca |
| **Hawk** | Não tem layout, mostra só texto | Nenhum | **1.3** | Sigmarion III, CE .NET 4.1 | Sim, 23/12/2026 | Foto vista; é a melhor prova visual |
| **WRP** (remoto) | Chrome atual em outro computador | Completo, no servidor | Feito pelo servidor | Portáteis com CE 2.0, em relatos de fórum | Sim, 25/12/2026 | Projeto aberto; uso em CE só em resumo de busca |
| **Browservice** (remoto) | Chromium 158 em outro computador | Completo, no servidor | Feito pelo servidor; trecho até o aparelho sem cifra | PCs antigos e PlayStation 3; **nenhum CE confirmado** | Sim, 19/12/2026 | Aberto na fonte |
| **Cobalt 27 pronto** (hipótese) | Chromium 138, publicado pelo Google | Completo, com JIT | Embutido no motor (dedução) | PlayStation Vita, em versão alfa; **nunca no CE** | Sim | Aberto na fonte; arquivo medido sem executar |

As fontes principais das linhas são os documentos do [Supernova](https://github.com/sakramentas/supernova/blob/main/CHANGELOG.md), do [Positron](https://github.com/lyk82468246/Positron/blob/main/.agents/KNOWN_LIMITATIONS.md), do [SfQtWebKit](https://github.com/datadiode/SfQtWebKit) e do [Endorphin](https://www.hpcfactor.com/news/858/new-windows-ce-80-endorphin-based-web-browser), do [Lysview](https://github.com/Lystic317/lysviewv2.0), do [Zetakey](https://www.hpcfactor.com/scl/1133/Zetakey_Solutions_Limited/Zetakey_HTML5_Browser/version_20180718), do [Internet Explorer 7](https://learn.microsoft.com/en-us/lifecycle/products/internet-explorer-7), do [Hawk](https://github.com/stingraze/Hawk), do [WRP](https://github.com/tenox7/wrp), do [Browservice](https://github.com/alex-286/browservice) e do [Cobaltium](https://github.com/WolffsRoom/Cobaltium).

Repare que há dois tipos de "melhor". O WebKit do Endorphin é um **prédio antigo e completo**: tem quase todos os cômodos, mas parou no padrão da época. Ele roda no Compact 2013, a versão seguinte à do seu carro; no CE 7 do Sensus, o parente dele é o WebKit usado pelo Lysview. O Supernova é uma **casa nova e pequena**: fala a língua de hoje, mas faltam cômodos inteiros. Para um site feito em 2026, falar a língua costuma pesar mais, porque sem isso o programa da página nem começa. Para um site que precisa de uma página dentro de outra, como um captcha, o prédio antigo tem a peça que a casa nova não tem, embora possa tropeçar no resto.

### O Supernova pela mesma régua

**O que ele tem.** Segundo a documentação do projeto, funcionam módulos de JavaScript, React, Vue, grades, variáveis de CSS, regras aninhadas e cores modernas ([lista](https://github.com/sakramentas/supernova/blob/main/docs/make-a-site-for-the-car.md), [CSS](https://github.com/sakramentas/supernova/blob/main/docs/architecture/css-support.md)). O Positron, o rival mais ativo entre os motores pequenos, declara que não tem módulos e deixa o JavaScript desligado por padrão. Uma das notas desta pesquisa diz que não existe porte público do QuickJS para Windows CE. Ela não abriu o seu projeto de propósito: o Supernova é esse caso.

**O que falta.** Não há `iframe` (a página dentro da página, usada por captchas e players), WebGL (gráficos 3D), `WebSocket` (conexão aberta para novidades ao vivo) nem `MediaSource` (a peça com que o YouTube entrega vídeo) ([guia](https://github.com/sakramentas/supernova/blob/main/docs/user-guide.md), [roteiro](https://github.com/sakramentas/supernova/blob/main/docs/roadmap.md)). Transições, animações e fontes próprias dos sites também não funcionam. A rede usa TLS 1.2, sem o 1.3, e faz um pedido por vez ([rede](https://github.com/sakramentas/supernova/blob/main/docs/architecture/networking.md)). Não há JIT. Uma busca no código também não achou WebAssembly, `indexedDB` nem `attachShadow`, três recursos comuns em aplicativos web maiores.

**Até onde foi provado, nas palavras do projeto.** O README diz que abrir sites e transformá-los em app foi provado em "a car with IHU 3.2 (version 0.4.0)", e que sites React, login e vídeo rodaram em "the simulator of the head unit, not yet in a car" ([README](https://github.com/sakramentas/supernova/blob/main/README.md)). O registro de mudanças é mais novo e conta mais: a 0.7.0 "ran in one car with IHU 3.2. A heavy page still left a black screen, and videos were not heard". A prévia 0.7.2 também rodou em carro. Os consertos desses defeitos vieram depois, e não há registro de que funcionem em carro: a versão atual, 0.7.4, está marcada como "Simulator only" ([mudanças](https://github.com/sakramentas/supernova/blob/main/CHANGELOG.md)). Não há registro de um site React aberto num carro, nem relato independente nas notas. IHU 3.0 só passou pelo simulador, e 3.1 não foi tentada.

O veredito justo, então: **o Supernova é o navegador nativo de linguagem mais moderna que encontrei no Windows CE, com o motor visto em carro, mas a versão atual ainda precisa dessa prova.** Os outros projetos nativos de 2026 também dependem quase só da palavra do autor.

## A web inteira já cabe na tela, se o motor morar fora

A segunda pergunta aceita uma troca: o aparelho vira uma janela, e o motor roda em outro lugar. É como assistir a um jogo pela televisão. O campo não cabe na sala, mas você vê tudo.

O **WRP** abre a página num Chrome atual e manda ao aparelho uma imagem clicável. Entre os dois servidores caseiros desta seção, é o único com relatos de uso em Windows CE: um membro do fórum HPC:Factor escreveu de um NEC MobilePro 800 com CE 2.0 ([tópico](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=20407&start=1)), e outro contou cerca de 15 segundos para abrir a página inicial da Wikipédia ([tópico](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=18729&start=1)). Ambos só em resumo de busca. Funciona, mas página a página.

O **Browservice** é mais fluido. Ele mostra a tela do Chromium 158 por meio de um pequeno programa em JavaScript, que envia toques e recebe só as partes que mudaram ([projeto](https://github.com/alex-286/browservice), aberto na fonte). O original foi abandonado em setembro de 2026, mas essa continuação está ativa. Os limites são claros: o som fica no servidor, o trecho até o aparelho não tem cifra, e **a lista de aparelhos confirmados não traz nenhum Windows CE**.

Num Volvo existe ainda o caminho do telefone. O Android Auto+ mostra o Android Auto na tela cheia do Sensus ([projeto](https://github.com/kamilpiwko/SensusAndroidAutoPlus)), e há apps não oficiais que abrem um navegador no Android Auto com o carro parado ([XDA](https://www.xda-developers.com/yes-you-can-use-a-web-browser-in-android-auto-when-youre-parked/), só em resumo de busca). Cada metade está documentada, mas não achei ninguém que tenha mostrado as duas juntas. O Windows CE também tem um cliente para controlar um PC a distância ([Microsoft](https://learn.microsoft.com/en-us/previous-versions/aa917490(v=msdn.10)), só em resumo de busca), mas não encontrei teste dele com um Windows atual.

### Um potencial escondido: o Supernova como janela

O maior obstáculo do Browservice em Windows CE é o navegador do outro lado, que precisa de um JavaScript razoável. Muitos navegadores de CE falham nisso, e **o Supernova tem justamente essa peça**. No papel, ele poderia ser a janela para um Chromium 158 instalado na sua casa, e abrir captchas, mapas 3D e outros sites que o motor próprio não alcança. Isso é dedução nossa; ninguém testou.

Há quatro condições. O carro só deixa sair `https` pela porta 443, então o servidor precisa de um túnel com certificado verdadeiro, como a sua documentação já avisa para aparelhos domésticos. O acesso precisa de senha, porque quem alcança o Browservice controla o navegador inteiro. E o seu roteiro recusa "a server that sees what people do". Um servidor próprio, só do dono do carro, é um caso diferente, mas a decisão é sua. Por fim, o Supernova faz um pedido por vez no carro; se o Browservice precisar de dois ao mesmo tempo, um toque pode ficar esperando pela imagem. O lado bom é que as primeiras tentativas cabem no programa de mesa e no simulador, sem carro.

## O salto possível é carregar o Chromium pronto

A terceira pergunta é como ir além dos dois. Até aqui parecia haver só duas escolhas: escrever cada peça à mão, como hoje, ou adaptar e compilar um motor gigante. A sua decisão de projeto número 1 recusa a segunda, por exigir "years of patches" ([decisões](https://github.com/sakramentas/supernova/blob/main/docs/architecture/decisions.md)). Ela cita até o Cobalt, mas pensando em adaptar e compilar o motor. Existe uma terceira escolha, que ela não considerou.

O Google mantém o **Cobalt**, um Chromium enxuto feito para o YouTube em televisores. Como cada TV tem um sistema diferente, o Cobalt foi desenhado para não conhecer nenhum. Ele traz uma lista fechada de pedidos ("me dê memória", "abra uma conexão", "mostre esta imagem"), e o fabricante da TV escreve as respostas. É como um motor de carro vendido com um conector padrão: você não abre o motor, fabrica o encaixe.

O tamanho desse encaixe é contável. O código do Cobalt registra **302 nomes: 114 da camada própria, chamada Starboard, e 188 no estilo do Linux** ([arquivo](https://github.com/youtube/cobalt/blob/main/starboard/elf_loader/exported_symbols.cc), contado na cópia local). O arquivo pronto que o Google publica pede **248** nomes. Quatro deles são opcionais e nem estão na lista, então restam cerca de 244 para responder ([versão 27.lts.30](https://github.com/youtube/cobalt/releases/tag/27.lts.30), medida sem executar). Muitos são simples, como copiar memória. Outros são trabalho sério, como fazer dezenas de tarefas andarem juntas.

### Alguém já provou a ideia, em outro aparelho

O **Cobaltium** faz isso no PlayStation Vita. Ele carrega o arquivo pronto do Google, sem compilar o Chromium, responde aos pedidos e desenha por cima abas e barra de endereço ([projeto](https://github.com/WolffsRoom/Cobaltium), aberto na fonte, palavra do autor). É uma versão alfa e serve também de aviso. As páginas levam de vários segundos a mais de um minuto, verificações contra robôs podem não terminar, e o vídeo só foi visto funcionando no emulador.

Comparado ao Vita, o Sensus 3.2 tem vantagens reais:

- **Memória.** O Vita oferece cerca de 365 MB. Uma unidade com IHU 3.2 mostrou 1.415 MB livres com o Supernova aberto ([documento](https://github.com/sakramentas/supernova/blob/main/docs/architecture/head-unit.md), visto em carro).
- **Permissão para o JIT.** Um JIT escreve instruções na memória e depois as executa, e muitos sistemas proíbem isso. O Vita precisou de um complemento instalado no sistema. No Sensus, o autor do PSXensus relata um teste em carro de 30/12/2026 em que um app comum conseguiu fazer isso ([PSXensus](https://github.com/pengee/PSXensus), aberto na fonte, palavra do autor). Só esse teste rodou no carro; o programa principal dele ainda não.
- **Quatro núcleos.** O mesmo projeto diz que o IHU 3.2 tem um R-Car H2 com quatro núcleos Cortex-A15. Um motor grande divide o trabalho entre muitas tarefas, então isso ajuda. Falta confirmar quantos núcleos o Windows CE do carro usa de fato.
- **Formato certo.** O Google publica uma versão que entrega números decimais do jeito que a unidade parece esperar (um detalhe chamado softfp). É a mesma convenção que o seu motor já usa.

E há uma peça que só o Supernova trouxe: a prova, em carro, de que código feito para Linux roda dentro de um programa do Windows CE 7, o seu "navio na garrafa" ([explicação](https://github.com/sakramentas/supernova/blob/main/docs/architecture/linux-on-ce.md)). As buscas não acharam mais ninguém fazendo isso. **O Cobaltium provou o motor fora do Linux; o Supernova provou o Linux dentro do CE. Ninguém juntou os dois**, e juntar não é só somar: a sua garrafa atual aceita uma única tarefa por programa, sem arquivos nem conexões próprias, e o Cobalt pede dezenas de tarefas com tudo isso.

### A pergunta que vem antes de todas

O processador tem 32 gavetas para contas com decimais e para cálculos de imagem, chamadas registradores. Quando o sistema troca de uma tarefa para outra, precisa guardar o conteúdo das gavetas e devolvê-lo depois, como uma bancada dividida entre turnos. O Windows CE 6 guardava só as 16 primeiras ([TI](http://processors.wiki.ti.com/index.php/WinCE-TIBSP_Neon/VFP_Considerations), só em resumo de busca). Para o CE 7, não achei resposta. O seu motor evita o problema usando só 16. **O arquivo pronto do Cobalt usa as outras 16 o tempo todo**, porque foi compilado com NEON, as instruções rápidas para imagem e vídeo. Se o sistema não as guardar, uma tarefa estraga as contas da outra, e o motor falha de modo imprevisível.

Aqui está o segundo potencial escondido. O Supernova já tem um teste exato para isso, que roda quando o player de vídeo abre pela primeira vez ([código do player](https://github.com/sakramentas/supernova/blob/main/src/host/video/player.c)). Conferi no histórico: ele existe desde a 0.6.0. E o registro de mudanças diz que vídeos rodaram, sem som, num carro com a 0.7.0. **Logo, o carro provavelmente já respondeu**, embora os documentos ainda digam "not yet seen in a car". É dedução nossa: não vi nenhum log de carro.

### A segunda pergunta: a porta estreita da rede

Um Chrome abre muitas conexões ao mesmo tempo, como um mercado com vários caixas. O carro trabalha com um caixa só: segundo a sua documentação, a unidade abre a saída para **um endereço por vez**, e a regra do projeto é nunca manter duas conexões juntas ([rede](https://github.com/sakramentas/supernova/blob/main/docs/architecture/networking.md)). O Cobalt espera abrir as próprias conexões, para vários endereços.

Talvez isso tenha saída. A mesma página conta que uma regra mais ampla do firewall funcionou em um carro e que ela pode bastar sem a permissão da unidade. Se bastar também para várias conexões, o problema some. Se não, seria preciso pôr todos os pedidos do Cobalt numa fila, e as páginas ficariam mais lentas. Ninguém testou, até onde vi.

### Os argumentos contra são bons

A sua decisão de ficar com peças pequenas continua forte. O arquivo do Cobalt tem **68,2 MB**, contra cerca de 14 MB do Supernova inteiro já instalado. Hoje cada site salvo como app leva uma cópia do motor. Com oito apps, seriam mais de 500 MB só de cópias, então seria preciso um motor compartilhado. O Cobalt 27 também não é o Chromium do dia: é a versão 138 ([mudanças do Cobalt](https://github.com/youtube/cobalt/blob/main/cobalt/CHANGELOG.md)), enquanto o Browservice já usa a 158. Ele vem configurado para rodar tudo num programa só, sem a cela que o Chrome comum usa para isolar páginas perigosas ([configuração](https://github.com/youtube/cobalt/blob/main/cobalt/app/cobalt_switch_defaults_starboard.cc)); num carro, isso pesa. E um defeito dentro dele é muito mais difícil de consertar sozinho.

Por isso a forma mais sensata talvez não seja trocar, e sim **somar**: o motor pequeno continua sendo o normal, leve e compreensível, e o grande entra só para sites que não abrem de outro jeito. O YouTube seria o primeiro candidato. Falta ao Supernova o `MediaSource`; o Cobalt o tem, mas pede que o aparelho decodifique o vídeo, e o Supernova já leva um decodificador. As peças parecem se encaixar, mas isso é projeto, não resultado.

As outras alternativas parecem piores. O WebKit retirou em 2026 o JIT para processadores ARM de 32 bits ([registro citado](https://github.com/oven-sh/bun/pull/36794)). O venetium traz o Chromium 150 a tablets com Windows RT, mas depende do Windows de mesa e de outra convenção de números ([projeto](https://github.com/hamed7ir/venetium)). Serve de catálogo de armadilhas, não de atalho.

## O que fazer primeiro, e o que cada resposta significa

A ordem segue uma regra: começar pela verificação mais barata que pode mudar todo o resto.

1. **Ler a resposta sobre as 32 gavetas.** Procure em qualquer log de carro com vídeo a linha `[video] the NEON registers are kept` ou `NOT kept`. Se os logs antigos se perderam, abra um dos vídeos de teste no carro parado, com um pendrive, e leia a linha `the player is up after ... ms, NEON` seguida de um número.
   - *`kept`, ou número 1 ou 2:* a porta do Cobalt pronto está aberta. É um bom sinal, não a prova final, porque o teste é curto e usa só quatro tarefas.
   - *`NOT kept`:* o arquivo pronto do Google está fora. Recompilar sem essas gavetas é incerto, porque o motor de JavaScript dele declara exigir NEON ([V8](https://raw.githubusercontent.com/v8/v8/main/BUILD.gn)). Ficam o motor pequeno e a janela remota.
   - *Número 0 sem a frase:* uma tentativa anterior deu errado ou foi cortada no meio, e o programa não repete sozinho. É preciso apagar a anotação `neon.txt` dos dados do app, por exemplo com uma versão de teste, e tentar de novo.

2. **Confirmar a 0.7.4 num carro.** Interessam três coisas: a página pesada ainda deixa a tela preta, o vídeo tem som, um site React abre.
   - *Se passar:* a base que conversa com o carro aguenta um motor maior, e o README pode ser atualizado, já que hoje está atrás do registro de mudanças.
   - *Se falhar:* conserte isso antes de tudo. Um motor mais pesado só pioraria o defeito.

3. **Testar o Supernova como janela do Browservice**, primeiro no programa de mesa e depois no simulador, que usa a rede como no carro.
   - *Se a tela aparecer e os toques chegarem:* você tem um caminho para a web completa, sem depender da pergunta 1.
   - *Se não:* o erro mostra qual recurso falta, e esse recurso provavelmente falta para outros sites também.

4. **Copiar dois acertos dos vizinhos, qualquer que seja a resposta 1.** O primeiro é o TLS 1.3: o Hawk o obteve com a biblioteca Mbed TLS 3.6. O segundo é guardar os programas dos sites já preparados. A ideia está no seu roteiro, e o Positron mediu algo parecido num aparelho real: o início de seus programas caiu de 2.774 para 253 milésimos de segundo ([registro](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md), palavra do autor). O motor é outro, então o ganho no Supernova precisa ser medido.

5. **Só com resposta positiva em 1 e 2, subir a escada do Cobalt, um degrau por vez.** Pare no primeiro que quebrar.
   - *Um app pequeno que pede centenas de MB e abre dezenas de tarefas:* se a unidade recusar, o limite é do carro, e nenhum motor grande caberá. Ninguém sabe ainda o que ela faz com o limite de memória declarado no pacote.
   - *Abrir duas conexões ao mesmo tempo, para endereços diferentes:* se a unidade recusar, o motor precisará de uma fila de pedidos, e convém saber disso antes de carregá-lo.
   - *Carregar o arquivo e completar a preparação interna:* se funcionar, o encaixe básico está certo.
   - *Rodar um cálculo em JavaScript com JIT:* se falhar só com JIT, há um modo mais lento sem ele, ainda não testado, e a rota continua.
   - *Mostrar uma página simples:* só aqui existe um resultado para contar aos outros.

6. **Perguntar ao sistema quantos núcleos ele usa.** Este é o terceiro potencial escondido, e vale mesmo sem o Cobalt. A sua visão geral diz que há "one processor for everything", e o motor faz tudo numa tarefa só.
   - *Se forem quatro:* trabalhos que não dependem da página, como decodificar imagens, poderiam ir para outro núcleo. A garrafa já carrega dois programas lado a lado, o motor e o player, então um terceiro seguiria o mesmo molde. Isso é dedução nossa, e o ganho precisa ser medido.
   - *Se for um:* o desenho atual está certo como está.

7. **Mandar uma mensagem à Ekioh.** Em 2020 um fundador disse que a empresa substituiu o Internet Explorer Mobile numa linha de aparelhos com Windows CE ([entrevista](https://www.quirksmode.org/blog/archives/2020/01/new_browser_on.html), só em resumo de busca). O mais provável é que fosse o produto deles baseado em WebKit. Se fosse o Flow, motor próprio e mais novo, a resposta da primeira pergunta deste relatório mudaria.

## Onde as fontes discordam

**O Chromium serve ou não para o CE?** Uma nota diz que a técnica não se transfere; outra a considera a melhor rota. As duas têm razão, sobre coisas diferentes. A primeira fala do venetium, preso ao Windows de mesa, e supõe aparelhos com 64 a 512 MB. A segunda fala do Cobalt, feito para sistemas estranhos, numa unidade com mais de 2.000 MB.

**Algum motor nativo lê o JavaScript atual?** A nota sobre portes responde que não, para todos os que listou. Ela não abriu o Supernova. Com ele, a frase deixa de valer para módulos e grades, mas continua valendo para o TLS 1.3: nenhum navegador nativo com layout que encontrei documenta essa versão.

**Existe compilador moderno para o CE 7?** Uma nota aponta um projeto que exclui o CE 7 de propósito. Outra encontrou o CeGCC com GCC 16.2, que cobre CE 6 e 7, embora sem suporte a várias tarefas ([versão](https://github.com/palian-tech/cegcc-build/releases/tag/v16.2.0-ce.4), aberta na fonte). A segunda é mais completa.

**O WebKit do Qt rodou mesmo no Compact 2013?** Uma nota só achou intenção no código. Outra achou o Endorphin e o repositório do motor, que mostra resultados de teste em imagens. Isso preenche a lacuna, mas não consegui abrir as imagens.

**Os seus próprios documentos também divergem.** O README trata vídeo como não visto em carro, e o registro de mudanças conta o contrário. A nota de lançamento da 0.7.2 fala só em simulação, e o registro diz que a prévia rodou em carro. A página de CSS diz que `position: sticky` não funciona, e a de renderização descreve suporte parcial.

**O que segue sem resposta.** O que sabemos dos limites do Windows CE vem em boa parte de resumos sobre as versões 3, 5, 6 e 2013, não da 7. Relatos de fórum, versões do Zetakey e do Endorphin e datas de suporte têm a mesma fragilidade. "Não encontrei" quer dizer isso mesmo: produtos fechados e fóruns antigos podem guardar mais.

## Conclusão

O bloqueio mudou de lugar. Por anos, faltaram ao Windows CE conexão segura e compiladores modernos; em 2026 as duas coisas existem. O que falta agora é a ligação entre um motor grande e o sistema, e a parte mais arriscada dela é um detalhe que se verifica com um vídeo e um pendrive.

Isso também muda o papel do Supernova. Ele foi pensado como um navegador feito de peças pequenas, mas o que tem de mais raro está embaixo: a janela, o som, a permissão de rede, a conversa com o carro e a técnica de rodar código de Linux ali dentro. Essa base pode carregar o motor de hoje, uma janela para um Chromium em casa ou, se as verificações passarem, o motor do Google. Vale cuidar dela como o produto principal, porque é a única parte que os três futuros têm em comum.
