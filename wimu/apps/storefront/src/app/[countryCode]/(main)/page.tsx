import { Metadata } from "next"

import FeaturedProducts from "@modules/home/components/featured-products"
import Hero from "@modules/home/components/hero"
import { listCollections } from "@lib/data/collections"
import { listCategories } from "@lib/data/categories"
import { getRegion } from "@lib/data/regions"
import LocalizedClientLink from "@modules/common/components/localized-client-link"
import { ArrowRight, TruckFast, ShieldCheck, ReplaySolid, ChatBubbleLeftRight } from "@medusajs/icons"

export const metadata: Metadata = {
  title: {
    absolute: "WIMU — Modern Alışverişin Yeni Dili",
  },
  description:
    "WIMU; tasarım, kalite ve özgünlüğü tek çatıda buluşturur. Çok kategorili modern alışveriş deneyimi.",
}

const CATEGORY_ACCENTS: Record<string, { gradient: string }> = {
  shirts: {
    gradient: "from-[#ff5c1c] to-[#ff8c42]",
  },
  sweatshirts: {
    gradient: "from-[#0e0b14] to-[#3b2f52]",
  },
  pants: {
    gradient: "from-[#1a7a6d] to-[#3aa795]",
  },
  merch: {
    gradient: "from-[#ffd23f] to-[#ff8c42]",
  },
}

const TRUST_ITEMS = [
  { icon: TruckFast, title: "Ücretsiz Kargo", desc: "500₺ üzeri tüm siparişlerde" },
  { icon: ReplaySolid, title: "Kolay İade", desc: "30 gün içinde koşulsuz iade" },
  { icon: ShieldCheck, title: "Güvenli Ödeme", desc: "256-bit SSL ile korunur" },
  { icon: ChatBubbleLeftRight, title: "7/24 Destek", desc: "Her zaman yanındayız" },
]

export default async function Home(props: {
  params: Promise<{ countryCode: string }>
}) {
  const params = await props.params

  const { countryCode } = params

  const region = await getRegion(countryCode)

  const [{ collections }, productCategories] = await Promise.all([
    listCollections({ fields: "id, handle, title" }),
    listCategories().catch(() => []),
  ])

  if (!collections || !region) {
    return null
  }

  const topCategories = (productCategories ?? [])
    .filter((c) => !c.parent_category)
    .slice(0, 4)

  return (
    <>
      <Hero />

      {/* Marquee strip */}
      <div className="bg-[#ff5c1c] py-3 overflow-hidden">
        <div className="animate-marquee flex whitespace-nowrap gap-8 w-max">
          {Array.from({ length: 2 }).map((_, i) => (
            <span
              key={i}
              className="flex items-center gap-8 text-sm font-semibold uppercase tracking-widest text-white"
            >
              {["Yeni Sezon", "Ücretsiz Kargo", "WIMU Koleksiyonu", "Sınırlı Stok", "Hızlı Teslimat"].map(
                (t) => (
                  <span key={t} className="flex items-center gap-8">
                    {t} <span className="text-black/30">•</span>
                  </span>
                )
              )}
            </span>
          ))}
        </div>
      </div>

      {/* Categories */}
      {topCategories.length > 0 && (
        <section className="content-container py-20">
          <div className="flex items-end justify-between gap-4">
            <div>
              <span className="eyebrow">Kategoriler</span>
              <h2 className="mt-3 font-display text-3xl font-bold tracking-tight text-[#0e0b14] sm:text-4xl">
                İhtiyacın olan her şey
              </h2>
            </div>
            <LocalizedClientLink
              href="/store"
              className="hidden sm:inline-flex items-center gap-2 text-sm font-semibold text-[#0e0b14]/70 hover:text-[#ff5c1c] transition-colors"
            >
              Tümünü Gör <ArrowRight className="h-4 w-4" />
            </LocalizedClientLink>
          </div>

          <div className="mt-10 grid grid-cols-2 gap-4 lg:grid-cols-4">
            {topCategories.map((c) => {
              const accent = CATEGORY_ACCENTS[c.handle] ?? CATEGORY_ACCENTS.merch
              return (
                <LocalizedClientLink
                  key={c.id}
                  href={`/categories/${c.handle}`}
                  className="group relative overflow-hidden rounded-2xl bg-white border border-black/[0.06] p-6 transition-all duration-300 hover:border-[#ff5c1c]/40 hover:shadow-[0_12px_48px_-12px_rgba(255,92,28,0.25)]"
                >
                  <div
                    className={`absolute -right-8 -top-8 h-28 w-28 rounded-full bg-gradient-to-br ${accent.gradient} opacity-10 transition-transform duration-300 group-hover:scale-150`}
                  />
                  <div className="relative">
                    <h3 className="font-display text-xl font-bold text-[#0e0b14]">
                      {c.name}
                    </h3>
                    <p className="mt-2 text-sm text-[#0e0b14]/50">
                      {c.category_children?.length ?? 0} alt kategori
                    </p>
                    <span className="mt-4 inline-flex items-center gap-1.5 text-sm font-semibold text-[#ff5c1c] opacity-0 transition-all duration-300 group-hover:opacity-100 translate-y-1 group-hover:translate-y-0">
                      Keşfet <ArrowRight className="h-4 w-4" />
                    </span>
                  </div>
                </LocalizedClientLink>
              )
            })}
          </div>
        </section>
      )}

      {/* Featured products */}
      <section className="bg-[#faf7f2] py-20">
        <div className="content-container">
          <div className="flex items-end justify-between gap-4">
            <div>
              <span className="eyebrow">Öne Çıkanlar</span>
              <h2 className="mt-3 font-display text-3xl font-bold tracking-tight text-[#0e0b14] sm:text-4xl">
                Bu hafta en çok sevilenler
              </h2>
            </div>
            <LocalizedClientLink
              href="/store"
              className="hidden sm:inline-flex items-center gap-2 text-sm font-semibold text-[#0e0b14]/70 hover:text-[#ff5c1c] transition-colors"
            >
              Tüm Ürünler <ArrowRight className="h-4 w-4" />
            </LocalizedClientLink>
          </div>
          <ul className="mt-10 grid grid-cols-1 gap-x-6 gap-y-10">
            <FeaturedProducts collections={collections} region={region} />
          </ul>
        </div>
      </section>

      {/* Trust strip */}
      <section className="content-container py-16">
        <div className="grid grid-cols-1 gap-6 sm:grid-cols-2 lg:grid-cols-4">
          {TRUST_ITEMS.map((item) => (
            <div
              key={item.title}
              className="flex items-start gap-4 rounded-2xl border border-black/[0.06] p-6"
            >
              <div className="flex h-11 w-11 shrink-0 items-center justify-center rounded-full bg-[#ff5c1c]/10 text-[#ff5c1c]">
                <item.icon className="h-5 w-5" />
              </div>
              <div>
                <h3 className="font-display font-bold text-[#0e0b14]">
                  {item.title}
                </h3>
                <p className="mt-1 text-sm text-[#0e0b14]/55">{item.desc}</p>
              </div>
            </div>
          ))}
        </div>
      </section>
    </>
  )
}
