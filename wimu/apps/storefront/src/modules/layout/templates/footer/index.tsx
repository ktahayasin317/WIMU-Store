import { listCategories } from "@lib/data/categories";
import { listCollections } from "@lib/data/collections";
import { clx } from "@modules/common/components/ui";

import LocalizedClientLink from "@modules/common/components/localized-client-link";
import NewsletterForm from "@modules/layout/components/newsletter-form";

export default async function Footer() {
  const { collections } = await listCollections({
    fields: "*products",
  });
  const productCategories = await listCategories();

  return (
    <footer className="border-t border-black/[0.06] w-full bg-[#0e0b14] text-white">
      <div className="content-container flex flex-col w-full">
        {/* Newsletter band */}
        <div className="flex flex-col gap-6 border-b border-white/10 py-16 md:flex-row md:items-center md:justify-between">
          <div>
            <h2 className="font-display text-2xl font-bold tracking-tight sm:text-3xl">
              Bültenimize katıl, <span className="text-[#ff5c1c]">fırsatları kaçırma.</span>
            </h2>
            <p className="mt-2 max-w-md text-sm text-white/50">
              Yeni ürünler, indirimler ve özel kampanyalardan ilk sen haberdar ol.
            </p>
          </div>
          <NewsletterForm />
        </div>

        {/* Link columns */}
        <div className="flex flex-col gap-y-10 py-14 md:flex-row md:justify-between">
          <div className="max-w-xs">
            <LocalizedClientLink
              href="/"
              className="font-display text-2xl font-bold tracking-tight"
            >
              WIMU<span className="text-[#ff5c1c]">.</span>
            </LocalizedClientLink>
            <p className="mt-4 text-sm leading-relaxed text-white/45">
              Modern tasarım, kaliteli ürünler ve özenli bir alışveriş
              deneyimi. WIMU her an her yerde seninle.
            </p>
          </div>

          <div className="text-sm gap-10 md:gap-x-16 grid grid-cols-2 sm:grid-cols-3">
            {productCategories && productCategories?.length > 0 && (
              <div className="flex flex-col gap-y-3">
                <span className="text-xs font-semibold uppercase tracking-[0.2em] text-[#ff5c1c]">
                  Kategoriler
                </span>
                <ul
                  className="grid grid-cols-1 gap-2"
                  data-testid="footer-categories"
                >
                  {productCategories?.slice(0, 6).map((c) => {
                    if (c.parent_category) {
                      return;
                    }

                    const children =
                      c.category_children?.map((child) => ({
                        name: child.name,
                        handle: child.handle,
                        id: child.id,
                      })) || null;

                    return (
                      <li
                        className="flex flex-col gap-2 text-white/55"
                        key={c.id}
                      >
                        <LocalizedClientLink
                          className={clx(
                            "transition-colors hover:text-[#ff5c1c]",
                            children && "font-semibold text-white/80"
                          )}
                          href={`/categories/${c.handle}`}
                          data-testid="category-link"
                        >
                          {c.name}
                        </LocalizedClientLink>
                        {children && (
                          <ul className="grid grid-cols-1 ml-3 gap-2">
                            {children &&
                              children.map((child) => (
                                <li key={child.id}>
                                  <LocalizedClientLink
                                    className="transition-colors hover:text-[#ff5c1c]"
                                    href={`/categories/${child.handle}`}
                                    data-testid="category-link"
                                  >
                                    {child.name}
                                  </LocalizedClientLink>
                                </li>
                              ))}
                          </ul>
                        )}
                      </li>
                    );
                  })}
                </ul>
              </div>
            )}
            {collections && collections.length > 0 && (
              <div className="flex flex-col gap-y-3">
                <span className="text-xs font-semibold uppercase tracking-[0.2em] text-[#ff5c1c]">
                  Koleksiyonlar
                </span>
                <ul
                  className={clx(
                    "grid grid-cols-1 gap-2 text-white/55",
                    {
                      "grid-cols-2": (collections?.length || 0) > 3,
                    }
                  )}
                >
                  {collections?.slice(0, 6).map((c) => (
                    <li key={c.id}>
                      <LocalizedClientLink
                        className="transition-colors hover:text-[#ff5c1c]"
                        href={`/collections/${c.handle}`}
                      >
                        {c.title}
                      </LocalizedClientLink>
                    </li>
                  ))}
                </ul>
              </div>
            )}
            <div className="flex flex-col gap-y-3">
              <span className="text-xs font-semibold uppercase tracking-[0.2em] text-[#ff5c1c]">
                Kurumsal
              </span>
              <ul className="grid grid-cols-1 gap-y-2 text-white/55">
                <li>
                  <LocalizedClientLink
                    href="/account"
                    className="transition-colors hover:text-[#ff5c1c]"
                  >
                    Hesabım
                  </LocalizedClientLink>
                </li>
                <li>
                  <LocalizedClientLink
                    href="/cart"
                    className="transition-colors hover:text-[#ff5c1c]"
                  >
                    Sepetim
                  </LocalizedClientLink>
                </li>
                <li>
                  <LocalizedClientLink
                    href="/store"
                    className="transition-colors hover:text-[#ff5c1c]"
                  >
                    Tüm Ürünler
                  </LocalizedClientLink>
                </li>
                <li>
                  <LocalizedClientLink
                    href="/collections"
                    className="transition-colors hover:text-[#ff5c1c]"
                  >
                    Koleksiyonlar
                  </LocalizedClientLink>
                </li>
              </ul>
            </div>
          </div>
        </div>

        {/* Bottom bar */}
        <div className="flex w-full flex-col gap-3 py-8 text-white/35 md:flex-row md:items-center md:justify-between">
          <span className="text-xs">
            © {new Date().getFullYear()} WIMU. Tüm hakları saklıdır.
          </span>
          <div className="flex items-center gap-6 text-xs">
            <span>Gizlilik</span>
            <span>Kullanım Koşulları</span>
            <span>Çerez Politikası</span>
          </div>
        </div>
      </div>
    </footer>
  );
}
