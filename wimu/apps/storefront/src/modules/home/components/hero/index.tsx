import { ArrowRight, Sparkles } from "@medusajs/icons"
import LocalizedClientLink from "@modules/common/components/localized-client-link"

const Hero = () => {
  return (
    <section className="relative overflow-hidden bg-[#0e0b14] text-white">
      {/* Ambient glow blobs */}
      <div aria-hidden className="pointer-events-none absolute inset-0">
        <div className="absolute -top-32 -right-24 h-[420px] w-[420px] rounded-full bg-[#ff5c1c]/25 blur-[120px]" />
        <div className="absolute bottom-0 -left-24 h-[360px] w-[360px] rounded-full bg-[#ffd23f]/15 blur-[110px]" />
        <div className="absolute inset-0 bg-noise opacity-60" />
      </div>

      <div className="content-container relative flex min-h-[72vh] flex-col items-start justify-center py-24">
        <span className="eyebrow animate-fade-up">
          <Sparkles className="h-4 w-4" />
          Yeni sezon WIMU seçkisi
        </span>

        <h1 className="animate-fade-up mt-6 max-w-3xl font-display text-5xl font-bold leading-[1.05] tracking-tight sm:text-6xl lg:text-7xl">
          Modern alışverişin
          <br />
          <span className="text-gradient-wimu">yeni dili.</span>
        </h1>

        <p className="animate-fade-up mt-6 max-w-xl text-lg leading-relaxed text-white/60 [animation-delay:120ms]">
          WIMU; tasarım, kalite ve özgünlüğü tek çatıda buluşturur. Her
          kategoriden özenle seçilmiş ürünleri keşfet.
        </p>

        <div className="animate-fade-up mt-10 flex flex-wrap items-center gap-4 [animation-delay:240ms]">
          <LocalizedClientLink
            href="/store"
            className="btn-primary-wimu glow-accent"
            data-testid="hero-cta"
          >
            Alışverişe Başla
            <ArrowRight className="h-4 w-4" />
          </LocalizedClientLink>
          <LocalizedClientLink
            href="/collections"
            className="btn-outline-wimu border-white/20 text-white hover:border-white hover:text-white"
          >
            Koleksiyonları Gör
          </LocalizedClientLink>
        </div>

        {/* Trust stats */}
        <div className="animate-fade-up mt-16 grid w-full max-w-2xl grid-cols-3 gap-6 border-t border-white/10 pt-8 [animation-delay:360ms]">
          {[
            { value: "24s", label: "hızlı teslimat" },
            { value: "15K+", label: "mutlu müşteri" },
            { value: "%100", label: "orijinal ürün" },
          ].map((s) => (
            <div key={s.label}>
              <div className="font-display text-2xl font-bold text-white">
                {s.value}
              </div>
              <div className="mt-1 text-xs uppercase tracking-wider text-white/40">
                {s.label}
              </div>
            </div>
          ))}
        </div>
      </div>
    </section>
  )
}

export default Hero
