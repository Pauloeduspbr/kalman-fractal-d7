//+------------------------------------------------------------------+
//|                                             TV_01_KalmanD7.mq5   |
//|   Porte MQL5 do indicador TradingView "Kalman D7"                |
//|   (Fractional EMA Kalman Filter [D7])                            |
//|   Pine v6 original: (c) et20tradeview — MPL-2.0                  |
//|                                                                  |
//| Toda a matematica vive em kalman_d7.dll (C++). Este arquivo      |
//| declara buffers, repassa ponteiros e plota.                      |
//|                                                                  |
//| Requer: Ferramentas > Opcoes > Expert Advisors >                 |
//|         "Permitir importacoes de DLL" HABILITADO.                |
//+------------------------------------------------------------------+
#property copyright "Porte C++/MQL5 — original (c) et20tradeview (MPL-2.0)"
#property link      "https://br.tradingview.com/script/c75aF3t1-Fractional-EMA-Kalman-Filter-D7/"
#property version   "1.00"
#property description "Kalman D7 — filtro de Kalman com EMA fracionario, engine C++ via kalman_d7.dll"

#property indicator_chart_window
#property indicator_buffers 19
#property indicator_plots   4

//--- plot 1: preenchimento entre os dois filtros (Pine: fill(p4,p5))
//    A 1a cor vale onde buffer1 > buffer2 (doc MQL5 DRAW_FILLING), ou seja
//    onde smooth_b > smooth_s => vermelho, espelhando o ternario do Pine
//    fillColor = smooths > smoothb ? aqua : red.
//    Tons escuros simulam a transparencia 80 do original sobre fundo escuro.
#property indicator_label1  "Kalman fill"
#property indicator_type1   DRAW_FILLING
#property indicator_color1  C'51,0,0', C'0,51,51'

//--- plot 2: filtro base — Pine color.rgb(230, 65, 195), linewidth 2
#property indicator_label2  "Kalman base"
#property indicator_type2   DRAW_LINE
#property indicator_color2  C'230,65,195'
#property indicator_width2  2

//--- plot 3: filtro rapido — Pine color.rgb(80, 100, 240), linewidth 2
#property indicator_label3  "Kalman fast"
#property indicator_type3   DRAW_LINE
#property indicator_color3  C'80,100,240'
#property indicator_width3  2

//--- plot 4: EMA fracionario (Pine: opcional via show_pul, roxo)
#property indicator_label4  "Fractional EMA"
#property indicator_type4   DRAW_LINE
#property indicator_color4  C'105,53,156'
#property indicator_width4  1

#define EXPECTED_ABI_VERSION 1

//--- Carimbo de build, visivel no nome curto e no log. O MT5 nao
//    recarrega um .ex5 recompilado por fora; sem o carimbo nao ha como
//    separar "codigo errado" de "binario velho em memoria".
#define KD7_BUILD "0723a"

#import "kalman_d7.dll"
int KalmanD7Version(void);
int KalmanD7Calculate(const double &src[], const double &high[], const double &low[], const double &cls[],
                      double &ema1[], double &ema2[], double &atr[],
                      double &kf_b[], double &pcov_b[], double &rvar_b[], double &rmaR_b[], double &rmaQ_b[], double &smooth_b[],
                      double &kf_s[], double &pcov_s[], double &rvar_s[], double &rmaR_s[], double &rmaQ_s[], double &smooth_s[],
                      int rates_total, int start,
                      double factor1, double factor2,
                      int r_ratio_b, double q_ratio_b, double r_gate_b,
                      int r_ratio_s, double q_ratio_s, double r_gate_s);
#import

//--- inputs (espelham os input() do Pine)
//
//  ATENCAO — NAO usar `input group` aqui. Em MQL5 o `input group` OCUPA UMA
//  POSICAO na lista de parametros de iCustom(): com ele presente, todos os
//  parametros seguintes chegam deslocados e o indicador roda com valores
//  errados sem emitir erro nenhum. Custou um ciclo inteiro de diagnostico
//  (ema1 batia, ema2 nao). Os grupos do Pine viram apenas prefixo no
//  comentario de cada input.
//
input bool               InpShowEMA   = false;        // [EMA] Show EMA
input ENUM_APPLIED_PRICE InpSource    = PRICE_CLOSE;  // [EMA] Source
input double             InpFactor1   = 0.5;          // [EMA] length1 (fracionario, >= 0.1)
input double             InpFactor2   = 0.5;          // [EMA] length2 (fracionario, >= 0.1)
input int                InpRBase     = 50;           // [Kalman] R base (lookback da incerteza)
input double             InpQBase     = 0.002;        // [Kalman] q multiplier base
input double             InpRGateBase = 1.0;          // [Kalman] R Gate Multiplier base
input int                InpRFast     = 50;           // [Kalman] R fast (lookback da incerteza)
input double             InpQFast     = 0.005;        // [Kalman] q multiplier fast
input double             InpRGateFast = 1.0;          // [Kalman] R Gate Multiplier fast

//--- buffers plotados
double BufFillB[];    // 0 — copia de smooth_b para o DRAW_FILLING
double BufFillS[];    // 1 — copia de smooth_s para o DRAW_FILLING
double BufSmoothB[];  // 2 — filtro base   (saida)
double BufSmoothS[];  // 3 — filtro rapido (saida)
//--- ARMADILHA 14: este buffer e SO exibicao. Ele recebe o valor do
//    estado (BufEma2State) quando InpShowEMA esta ligado e EMPTY_VALUE
//    quando desligado. DRAW_NONE sozinho NAO basta: o MT5 persiste
//    cor/estilo do plot no grafico e os restaura por cima do OnInit —
//    enquanto o buffer tiver dado, ele tem o que desenhar (foi a linha
//    fantasma do #16). E zerar o buffer ANTIGO in-place era impossivel:
//    a DLL le ema2[i-1] como estado (kalman_d7.cpp linha 184) e a EMA
//    fracionaria e a MEDIDA dos dois ramos do Kalman; um EMPTY_VALUE
//    (DBL_MAX) no estado explodiria as duas linhas no tick seguinte.
double BufEma2[];     // 4 — EMA fracionario (APENAS exibicao)

//--- buffers de calculo (estado recorrente preservado entre ticks)
double BufEma1[];     // 5
double BufAtr[];      // 6
double BufKfB[];      // 7
double BufPcovB[];    // 8
double BufRvarB[];    // 9
double BufRmaRB[];    // 10
double BufRmaQB[];    // 11
double BufKfS[];      // 12
double BufPcovS[];    // 13
double BufRvarS[];    // 14
double BufRmaRS[];    // 15
double BufRmaQS[];    // 16
double BufSrc[];      // 17 — preco aplicado (input "Source")
double BufEma2State[];// 18 — ESTADO do EMA fracionario (a DLL le [i-1])

//+------------------------------------------------------------------+
int OnInit()
{
   const int dll_version = KalmanD7Version();
   if(dll_version != EXPECTED_ABI_VERSION)
   {
      PrintFormat("[TV_01_KalmanD7] ABI incompativel: kalman_d7.dll=%d, esperado=%d. "
                  "Recompile a DLL (cpp/01_kalman_d7/build.sh).",
                  dll_version, EXPECTED_ABI_VERSION);
      return INIT_FAILED;
   }

   if(InpFactor1 < 0.1 || InpFactor2 < 0.1)
   {
      PrintFormat("[TV_01_KalmanD7] factor fora do dominio (minval=0.1): f1=%.4f f2=%.4f",
                  InpFactor1, InpFactor2);
      return INIT_PARAMETERS_INCORRECT;
   }
   if(InpRBase < 1 || InpRFast < 1)
   {
      PrintFormat("[TV_01_KalmanD7] R base/fast devem ser >= 1: %d / %d", InpRBase, InpRFast);
      return INIT_PARAMETERS_INCORRECT;
   }

   SetIndexBuffer(0,  BufFillB,   INDICATOR_DATA);
   SetIndexBuffer(1,  BufFillS,   INDICATOR_DATA);
   SetIndexBuffer(2,  BufSmoothB, INDICATOR_DATA);
   SetIndexBuffer(3,  BufSmoothS, INDICATOR_DATA);
   SetIndexBuffer(4,  BufEma2,    INDICATOR_DATA);
   SetIndexBuffer(5,  BufEma1,    INDICATOR_CALCULATIONS);
   SetIndexBuffer(6,  BufAtr,     INDICATOR_CALCULATIONS);
   SetIndexBuffer(7,  BufKfB,     INDICATOR_CALCULATIONS);
   SetIndexBuffer(8,  BufPcovB,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(9,  BufRvarB,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(10, BufRmaRB,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(11, BufRmaQB,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(12, BufKfS,     INDICATOR_CALCULATIONS);
   SetIndexBuffer(13, BufPcovS,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(14, BufRvarS,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(15, BufRmaRS,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(16, BufRmaQS,   INDICATOR_CALCULATIONS);
   SetIndexBuffer(17, BufSrc,     INDICATOR_CALCULATIONS);
   SetIndexBuffer(18, BufEma2State, INDICATOR_CALCULATIONS);

   //--- indice 0 = barra mais antiga, igual aos arrays de OnCalculate
   ArraySetAsSeries(BufFillB,   false);
   ArraySetAsSeries(BufFillS,   false);
   ArraySetAsSeries(BufSmoothB, false);
   ArraySetAsSeries(BufSmoothS, false);
   ArraySetAsSeries(BufEma2,    false);
   ArraySetAsSeries(BufEma1,    false);
   ArraySetAsSeries(BufAtr,     false);
   ArraySetAsSeries(BufKfB,     false);
   ArraySetAsSeries(BufPcovB,   false);
   ArraySetAsSeries(BufRvarB,   false);
   ArraySetAsSeries(BufRmaRB,   false);
   ArraySetAsSeries(BufRmaQB,   false);
   ArraySetAsSeries(BufKfS,     false);
   ArraySetAsSeries(BufPcovS,   false);
   ArraySetAsSeries(BufRvarS,   false);
   ArraySetAsSeries(BufRmaRS,   false);
   ArraySetAsSeries(BufRmaQS,   false);
   ArraySetAsSeries(BufSrc,     false);
   ArraySetAsSeries(BufEma2State, false);

   //--- Pine: show_pul controla a exibicao do EMA fracionario.
   //    O DRAW_NONE fica como defesa em profundidade; a garantia real
   //    e o buffer 4 receber EMPTY_VALUE quando desligado (ver
   //    OnCalculate) — armadilha 14.
   PlotIndexSetInteger(3, PLOT_DRAW_TYPE, InpShowEMA ? DRAW_LINE : DRAW_NONE);

   IndicatorSetString(INDICATOR_SHORTNAME,
                      StringFormat("Kalman D7 b%s (%.2f/%.2f)", KD7_BUILD, InpFactor1, InpFactor2));
   IndicatorSetInteger(INDICATOR_DIGITS, _Digits);

   PrintFormat("[TV_01_KalmanD7] build %s | showEMA=%s | f=%.2f/%.2f | Rb=%d qb=%.4f | Rf=%d qf=%.4f",
               KD7_BUILD, InpShowEMA ? "ON" : "off",
               InpFactor1, InpFactor2, InpRBase, InpQBase, InpRFast, InpQFast);

   return INIT_SUCCEEDED;
}

//+------------------------------------------------------------------+
//| Preco aplicado (o input "Source" do Pine)                        |
//+------------------------------------------------------------------+
void FillSource(const int from, const int rates_total,
                const double &open[], const double &high[],
                const double &low[],  const double &close[])
{
   for(int i = from; i < rates_total; ++i)
   {
      switch(InpSource)
      {
         case PRICE_OPEN:     BufSrc[i] = open[i];                                   break;
         case PRICE_HIGH:     BufSrc[i] = high[i];                                   break;
         case PRICE_LOW:      BufSrc[i] = low[i];                                    break;
         case PRICE_MEDIAN:   BufSrc[i] = (high[i] + low[i]) / 2.0;                  break;
         case PRICE_TYPICAL:  BufSrc[i] = (high[i] + low[i] + close[i]) / 3.0;       break;
         case PRICE_WEIGHTED: BufSrc[i] = (high[i] + low[i] + 2.0*close[i]) / 4.0;   break;
         default:             BufSrc[i] = close[i];                                  break;
      }
   }
}

//+------------------------------------------------------------------+
int OnCalculate(const int rates_total,
                const int prev_calculated,
                const datetime &time[],
                const double &open[],
                const double &high[],
                const double &low[],
                const double &close[],
                const long &tick_volume[],
                const long &volume[],
                const int &spread[])
{
   if(rates_total <= 0)
      return 0;

   //--- recalcula sempre a ultima barra (muda a cada tick)
   int start = (prev_calculated > 1) ? prev_calculated - 1 : 0;
   if(start < 0) start = 0;

   FillSource(start, rates_total, open, high, low, close);

   //--- o estado do EMA fracionario vive em BufEma2State (calc buffer),
   //    NUNCA no buffer do plot: a DLL le ema2[i-1] entre ticks, e o
   //    buffer do plot precisa poder ficar vazio quando o usuario
   //    desliga a exibicao (armadilha 14)
   const int rc = KalmanD7Calculate(BufSrc, high, low, close,
                                    BufEma1, BufEma2State, BufAtr,
                                    BufKfB, BufPcovB, BufRvarB, BufRmaRB, BufRmaQB, BufSmoothB,
                                    BufKfS, BufPcovS, BufRvarS, BufRmaRS, BufRmaQS, BufSmoothS,
                                    rates_total, start,
                                    InpFactor1, InpFactor2,
                                    InpRBase, InpQBase, InpRGateBase,
                                    InpRFast, InpQFast, InpRGateFast);
   if(rc < 0)
   {
      PrintFormat("[TV_01_KalmanD7] KalmanD7Calculate falhou (rc=%d, rates_total=%d, start=%d)",
                  rc, rates_total, start);
      return 0;
   }

   //--- o DRAW_FILLING precisa dos proprios buffers; a EMA de exibicao
   //    so recebe dado com o input ligado — plot desligado => buffer
   //    VAZIO, que e a unica forma que o MT5 respeita
   for(int i = start; i < rates_total; ++i)
   {
      BufFillB[i] = BufSmoothB[i];
      BufFillS[i] = BufSmoothS[i];
      BufEma2[i]  = (InpShowEMA && MathIsValidNumber(BufEma2State[i]))
                    ? BufEma2State[i] : EMPTY_VALUE;
   }

   return rates_total;
}
//+------------------------------------------------------------------+
