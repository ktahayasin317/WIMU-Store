import { Suspense } from "react"

import { OptionValueIds } from "@lib/util/product-option-filters"
import SkeletonProductGrid from "@modules/skeletons/templates/skeleton-product-grid"
import RefinementList from "@modules/store/components/refinement-list"
import { SortOptions } from "@modules/store/components/refinement-list/sort-products"

import PaginatedProducts from "./paginated-products"

const StoreTemplate = ({
  sortBy,
  page,
  countryCode,
  optionValueIds,
}: {
  sortBy?: SortOptions
  page?: string
  countryCode: string
  optionValueIds?: OptionValueIds
}) => {
  const pageNumber = page ? parseInt(page) : 1
  const sort = sortBy || "created_at"

  return (
    <div className="content-container py-10" data-testid="category-container">
      <div className="mb-8">
        <span className="eyebrow">WIMU Koleksiyonu</span>
        <h1
          className="mt-3 font-display text-3xl font-bold tracking-tight text-[#0e0b14] sm:text-4xl"
          data-testid="store-page-title"
        >
          Tüm Ürünler
        </h1>
        <p className="mt-2 max-w-lg text-sm text-[#0e0b14]/55">
          Her kategoriden özenle seçilmiş ürünler. İhtiyacın olan her şey tek
          çatı altında.
        </p>
      </div>
      <div className="flex flex-col gap-6 lg:flex-row lg:items-start">
        <RefinementList sortBy={sort} />
        <div className="w-full">
          <Suspense fallback={<SkeletonProductGrid />}>
            <PaginatedProducts
              sortBy={sort}
              page={pageNumber}
              countryCode={countryCode}
              optionValueIds={optionValueIds}
            />
          </Suspense>
        </div>
      </div>
    </div>
  )
}

export default StoreTemplate
