"use client"

import { useState } from "react"

const NewsletterForm = () => {
  const [email, setEmail] = useState("")
  const [status, setStatus] = useState<"idle" | "loading" | "success" | "error">("idle")
  const [message, setMessage] = useState("")

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault()

    if (!email.trim()) {
      setStatus("error")
      setMessage("Lütfen e-posta adresini gir.")
      return
    }

    setStatus("loading")
    try {
      const res = await fetch(
        `${process.env.NEXT_PUBLIC_MEDUSA_BACKEND_URL}/store/newsletter`,
        {
          method: "POST",
          headers: {
            "Content-Type": "application/json",
            "x-publishable-api-key":
              process.env.NEXT_PUBLIC_MEDUSA_PUBLISHABLE_KEY || "",
          },
          body: JSON.stringify({ email }),
        }
      )
      const data = await res.json()
      if (!res.ok) {
        throw new Error(data.message || "Bir sorun oluştu.")
      }
      setStatus("success")
      setMessage(data.message || "Teşekkürler!")
      setEmail("")
    } catch (err) {
      setStatus("error")
      setMessage(err instanceof Error ? err.message : "Bir sorun oluştu.")
    }
  }

  return (
    <div className="w-full max-w-md">
      <form onSubmit={handleSubmit} className="flex w-full gap-2">
        <input
          type="email"
          value={email}
          onChange={(e) => setEmail(e.target.value)}
          placeholder="E-posta adresin"
          aria-label="E-posta adresin"
          className="w-full rounded-full border border-white/15 bg-white/5 px-5 py-3 text-sm text-white placeholder:text-white/35 outline-none transition-colors focus:border-[#ff5c1c]"
        />
        <button
          type="submit"
          disabled={status === "loading"}
          className="btn-primary-wimu shrink-0 disabled:opacity-50"
        >
          {status === "loading" ? "..." : "Katıl"}
        </button>
      </form>

      {status === "success" && (
        <p className="mt-3 flex items-center gap-2 text-sm text-emerald-400">
          <span aria-hidden className="text-base leading-none">✓</span> {message}
        </p>
      )}
      {status === "error" && (
        <p className="mt-3 flex items-center gap-2 text-sm text-red-400">
          <span aria-hidden className="text-base leading-none">✕</span> {message}
        </p>
      )}
    </div>
  )
}

export default NewsletterForm
