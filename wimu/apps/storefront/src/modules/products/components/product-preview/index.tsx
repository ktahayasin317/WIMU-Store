import { getProductPrice } from "@lib/util/get-product-price"
import { HttpTypes } from "@medusajs/types"
import LocalizedClientLink from "@modules/common/components/localized-client-link"
import Thumbnail from "../thumbnail"
import PreviewPrice from "./price"

export default async function ProductPreview({
  product,
  isFeatured,
  region: _region,
}: {
  product: HttpTypes.StoreProduct
  isFeatured?: boolean
  region: HttpTypes.StoreRegion
}) {
  const { cheapestPrice } = getProductPrice({
    product,
  })

  return (
    <LocalizedClientLink
      href={`/products/${product.handle}`}
      className="group flex flex-col"
    >
      <div
        data-testid="product-wrapper"
        className="flex h-full flex-col"
      >
        <div className="overflow-hidden rounded-2xl bg-[#f6f6f4]">
          <Thumbnail
            thumbnail={product.thumbnail}
            images={product.images}
            size="full"
            isFeatured={isFeatured}
          />
        </div>
        <div className="mt-4 flex items-start justify-between gap-3">
          <div>
            <h3
              className="text-sm font-semibold text-[#0e0b14] transition-colors group-hover:text-[#ff5c1c]"
              data-testid="product-title"
            >
              {product.title}
            </h3>
            <span className="mt-0.5 block text-xs uppercase tracking-wider text-[#0e0b14]/40">
              {product.categories?.[0]?.name ?? "WIMU"}
            </span>
          </div>
          <div className="shrink-0">
            {cheapestPrice && <PreviewPrice price={cheapestPrice} />}
          </div>
        </div>
      </div>
    </LocalizedClientLink>
  )
}
