//+------------------------------------------------------------------+
//| test_kalman.cpp — teste de mesa da DLL kalman_d7.dll             |
//| Carrega a DLL REAL (LoadLibrary), validando ABI + matematica.    |
//|                                                                  |
//| T1 contrato ABI                                                   |
//| T2 fail-fast em argumento invalido                                |
//| T3 warmup do ATR: NaN antes de 14 barras, valido a partir dai     |
//| T4 buffers PLOTADOS (smooth_b/smooth_s) nunca contem NaN          |
//| T5 CRITICO: incremental (como o MQL5 faz por tick) == completo    |
//| T6 sanidade: o filtro segue o preco numa tendencia                |
//| T7 os dois ramos divergem (q rapido != q base), senao o porte     |
//|    estaria colapsando os dois filtros num so                      |
//+------------------------------------------------------------------+
#include <windows.h>
#include <cstdio>
#include <cmath>
#include <vector>

typedef int (__stdcall *fn_version_t)(void);
typedef int (__stdcall *fn_calc_t)(const double*, const double*, const double*, const double*,
                                   double*, double*, double*,
                                   double*, double*, double*, double*, double*, double*,
                                   double*, double*, double*, double*, double*, double*,
                                   int, int, double, double,
                                   int, double, double, int, double, double);

static fn_version_t KalmanD7Version   = nullptr;
static fn_calc_t    KalmanD7Calculate = nullptr;

static int g_fail = 0;

static void check(bool ok, const char *name, const char *detail = "")
{
   std::printf("%-6s %s %s\n", ok ? "[ OK ]" : "[FAIL]", name, detail);
   if(!ok) ++g_fail;
}

static bool is_na(double x) { return x != x; }

//--- espelha os buffers do indicador MQL5
struct Buffers
{
   std::vector<double> ema1, ema2, atr;
   std::vector<double> kf_b, pcov_b, rvar_b, rmaR_b, rmaQ_b, smooth_b;
   std::vector<double> kf_s, pcov_s, rvar_s, rmaR_s, rmaQ_s, smooth_s;

   explicit Buffers(int n)
      : ema1(n,0), ema2(n,0), atr(n,0),
        kf_b(n,0), pcov_b(n,0), rvar_b(n,0), rmaR_b(n,0), rmaQ_b(n,0), smooth_b(n,0),
        kf_s(n,0), pcov_s(n,0), rvar_s(n,0), rmaR_s(n,0), rmaQ_s(n,0), smooth_s(n,0) {}
};

static int call(const std::vector<double> &src, const std::vector<double> &hi,
                const std::vector<double> &lo, const std::vector<double> &cl,
                Buffers &b, int total, int start)
{
   return KalmanD7Calculate(src.data(), hi.data(), lo.data(), cl.data(),
                            b.ema1.data(), b.ema2.data(), b.atr.data(),
                            b.kf_b.data(), b.pcov_b.data(), b.rvar_b.data(),
                            b.rmaR_b.data(), b.rmaQ_b.data(), b.smooth_b.data(),
                            b.kf_s.data(), b.pcov_s.data(), b.rvar_s.data(),
                            b.rmaR_s.data(), b.rmaQ_s.data(), b.smooth_s.data(),
                            total, start,
                            0.5, 0.5,
                            50, 0.002, 1.0,
                            50, 0.005, 1.0);
}

int main()
{
   HMODULE h = LoadLibraryA("kalman_d7.dll");
   if(!h) { std::printf("[FAIL] LoadLibrary: erro %lu\n", GetLastError()); return 1; }

   KalmanD7Version   = (fn_version_t)(void*)GetProcAddress(h, "KalmanD7Version");
   KalmanD7Calculate = (fn_calc_t)(void*)GetProcAddress(h, "KalmanD7Calculate");
   if(!KalmanD7Version || !KalmanD7Calculate)
   { std::printf("[FAIL] GetProcAddress\n"); return 1; }

   const int N = 600;

   //--- OHLC sintetico coerente (high >= close >= low)
   std::vector<double> cl(N), hi(N), lo(N), src(N);
   for(int i = 0; i < N; ++i)
   {
      const double base = 1000.0 + 0.4*i + 15.0*std::sin(i/11.0) + 4.0*std::sin(i/2.7);
      const double rng  = 2.0 + 1.5*std::fabs(std::sin(i/5.0));
      cl[i]  = base;
      hi[i]  = base + rng;
      lo[i]  = base - rng;
      src[i] = base;                 // Source = close
   }

   //--- T1
   check(KalmanD7Version() == 1, "T1 ABI version == 1");

   //--- T2
   {
      Buffers b(N);
      const int r1 = KalmanD7Calculate(nullptr, hi.data(), lo.data(), cl.data(),
                                       b.ema1.data(), b.ema2.data(), b.atr.data(),
                                       b.kf_b.data(), b.pcov_b.data(), b.rvar_b.data(),
                                       b.rmaR_b.data(), b.rmaQ_b.data(), b.smooth_b.data(),
                                       b.kf_s.data(), b.pcov_s.data(), b.rvar_s.data(),
                                       b.rmaR_s.data(), b.rmaQ_s.data(), b.smooth_s.data(),
                                       N, 0, 0.5, 0.5, 50, 0.002, 1.0, 50, 0.005, 1.0);
      Buffers b2(N);
      const int r2 = call(src, hi, lo, cl, b2, 0, 0);
      check(r1 == -1 && r2 == -1, "T2 fail-fast em argumento invalido");
   }

   //--- referencia: recalculo completo
   Buffers ref(N);
   check(call(src, hi, lo, cl, ref, N, 0) == N, "T0 recalculo completo retorna rates_total");

   //--- T3 warmup do ATR (ta.rma semeado por ta.sma de 14)
   {
      bool na_before = true, valid_after = true;
      for(int i = 0; i < 13; ++i) if(!is_na(ref.atr[i])) { na_before = false; break; }
      for(int i = 13; i < N; ++i) if(is_na(ref.atr[i]))  { valid_after = false; break; }
      char d[128];
      std::snprintf(d, sizeof(d), "(atr[12]=%s atr[13]=%.6f)",
                    is_na(ref.atr[12]) ? "na" : "num", ref.atr[13]);
      check(na_before && valid_after, "T3 ATR: na ate a barra 12, valido da 13 em diante", d);
   }

   //--- T4 buffers plotados nunca NaN (senao o MT5 desenha lixo)
   {
      bool ok = true;
      for(int i = 0; i < N; ++i)
         if(is_na(ref.smooth_b[i]) || is_na(ref.smooth_s[i]) || is_na(ref.ema2[i])) { ok = false; break; }
      check(ok, "T4 smooth_b / smooth_s / ema2 sem NaN");
   }

   //--- T5 CRITICO: incremental == completo
   {
      Buffers inc(N);
      int prev_calculated = 0;

      for(int total = 1; total <= N; ++total)
      {
         const int start = (prev_calculated > 1) ? prev_calculated - 1 : 0;

         // 3 ticks repintando a barra corrente antes do fechamento
         for(int t = 0; t < 3; ++t)
         {
            std::vector<double> s2(src.begin(), src.begin()+total);
            std::vector<double> c2(cl.begin(),  cl.begin()+total);
            std::vector<double> h2(hi.begin(),  hi.begin()+total);
            std::vector<double> l2(lo.begin(),  lo.begin()+total);
            const double f = 1.0 + 0.0005*(t+1);
            s2[total-1] *= f; c2[total-1] *= f; h2[total-1] *= f; l2[total-1] *= f;
            call(s2, h2, l2, c2, inc, total, start);
         }
         call(src, hi, lo, cl, inc, total, start);
         prev_calculated = total;
      }

      double md_b = 0.0, md_s = 0.0;
      int worst = -1;
      for(int i = 0; i < N; ++i)
      {
         const double db = std::fabs(inc.smooth_b[i] - ref.smooth_b[i]);
         const double ds = std::fabs(inc.smooth_s[i] - ref.smooth_s[i]);
         if(db > md_b) { md_b = db; worst = i; }
         if(ds > md_s) md_s = ds;
      }
      char d[160];
      std::snprintf(d, sizeof(d), "(base=%.3e rapido=%.3e barra %d)", md_b, md_s, worst);
      check(md_b < 1e-10 && md_s < 1e-10, "T5 incremental == recalculo completo", d);
   }

   //--- T6 sanidade: o filtro acompanha o preco DEPOIS da convergencia.
   //    O estado nasce em ema2[0] ~ 1.78x preco (nz(sum[1])=0 na 1a barra
   //    do pine_ema) e o ATR e na durante 13 barras, entao o ganho de
   //    Kalman comeca minusculo. A correcao e quadratica:
   //    n ~ residual0^2 / (2*p_cov*ATR^2). Serie longa para medir isso.
   {
      const int M = 30000;
      std::vector<double> c2(M), h2(M), l2(M), s2(M);
      for(int i = 0; i < M; ++i)
      {
         const double base = 1000.0 + 15.0*std::sin(i/220.0) + 4.0*std::sin(i/37.0);
         const double rng  = 2.0 + 1.5*std::fabs(std::sin(i/5.0));
         c2[i] = base; h2[i] = base + rng; l2[i] = base - rng; s2[i] = base;
      }
      Buffers bl(M);
      call(s2, h2, l2, c2, bl, M, 0);

      //--- primeira barra em que o filtro chega a 1% do preco
      int converged_at = -1;
      for(int i = 0; i < M; ++i)
         if(std::fabs(bl.smooth_b[i] - c2[i]) < 0.01 * c2[i]) { converged_at = i; break; }

      double err = 0.0; int n = 0;
      for(int i = M - 500; i < M; ++i) { err += std::fabs(bl.smooth_b[i] - c2[i]); ++n; }
      const double avg = err / n;

      char d[192];
      std::snprintf(d, sizeof(d), "(convergiu na barra %d; erro medio final=%.4f sobre preco ~%.0f)",
                    converged_at, avg, c2[M-1]);
      check(avg < 10.0 && converged_at > 0, "T6 filtro converge e acompanha o preco", d);
   }

   //--- T7 os dois ramos precisam diferir (q 0.002 vs 0.005)
   {
      double maxd = 0.0;
      for(int i = 200; i < N; ++i)
         maxd = std::fmax(maxd, std::fabs(ref.smooth_b[i] - ref.smooth_s[i]));
      char d[128];
      std::snprintf(d, sizeof(d), "(max separacao=%.6f)", maxd);
      check(maxd > 1e-6, "T7 ramo base e ramo rapido divergem", d);
   }

   FreeLibrary(h);
   std::printf("\n%s  (%d falha(s))\n", g_fail == 0 ? "TODOS OS TESTES PASSARAM" : "TESTES FALHARAM", g_fail);
   return g_fail == 0 ? 0 : 1;
}
