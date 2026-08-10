import { getBaseURL } from "@lib/util/env"
import { Metadata } from "next"
import { Inter, Space_Grotesk } from "next/font/google"
import GoogleAnalytics from "@modules/common/components/google-analytics"
import "styles/globals.css"

const inter = Inter({
  subsets: ["latin", "latin-ext"],
  variable: "--font-inter",
  display: "swap",
})

const spaceGrotesk = Space_Grotesk({
  subsets: ["latin", "latin-ext"],
  variable: "--font-space-grotesk",
  display: "swap",
})

export const metadata: Metadata = {
  metadataBase: new URL(getBaseURL()),
  title: {
    default: "WIMU — Modern Alışverişin Yeni Dili",
    template: "%s | WIMU",
  },
  description:
    "WIMU, modern tasarım ve kaliteli ürünleri bir araya getiren çok kategorili alışveriş deneyimidir.",
  keywords: ["wimu", "alışveriş", "mağaza", "moda", "e-ticaret"],
  openGraph: {
    title: "WIMU — Modern Alışverişin Yeni Dili",
    description:
      "WIMU, modern tasarım ve kaliteli ürünleri bir araya getiren çok kategorili alışveriş deneyimidir.",
    siteName: "WIMU",
    locale: "tr_TR",
    type: "website",
  },
  twitter: {
    card: "summary_large_image",
    title: "WIMU — Modern Alışverişin Yeni Dili",
    description:
      "WIMU, modern tasarım ve kaliteli ürünleri bir araya getiren çok kategorili alışveriş deneyimidir.",
  },
}

export default function RootLayout(props: { children: React.ReactNode }) {
  return (
    <html lang="tr" data-mode="light" className={`${inter.variable} ${spaceGrotesk.variable}`}>
      <body className="font-sans">
        <main className="relative">{props.children}</main>
        <GoogleAnalytics />
      </body>
    </html>
  )
}
