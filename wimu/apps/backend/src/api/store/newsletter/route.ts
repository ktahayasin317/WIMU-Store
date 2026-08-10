import { MedusaRequest, MedusaResponse } from "@medusajs/framework/http"
import { writeFileSync, readFileSync, mkdirSync, existsSync } from "fs"
import { join } from "path"

// WIMU bülten aboneleri — basit JSON dosya deposu.
// İleride bir e-posta servisi (ör. Resend) bağlanarak otomatik
// kampanya gönderimi eklenebilir.
const DATA_DIR = join(process.cwd(), ".data")
const SUBSCRIBERS_FILE = join(DATA_DIR, "newsletter-subscribers.json")

type Subscriber = {
  email: string
  subscribedAt: string
}

function readSubscribers(): Subscriber[] {
  if (!existsSync(SUBSCRIBERS_FILE)) {
    return []
  }
  try {
    return JSON.parse(readFileSync(SUBSCRIBERS_FILE, "utf8"))
  } catch {
    return []
  }
}

function saveSubscribers(subscribers: Subscriber[]) {
  mkdirSync(DATA_DIR, { recursive: true })
  writeFileSync(SUBSCRIBERS_FILE, JSON.stringify(subscribers, null, 2))
}

/**
 * POST /store/newsletter
 * Bülten aboneliği kaydeder. { email } gövdesi bekler.
 */
export const POST = async (req: MedusaRequest, res: MedusaResponse) => {
  const { email } = (req.body ?? {}) as { email?: string }

  if (!email || typeof email !== "string") {
    return res.status(400).json({ message: "E-posta adresi gereklidir." })
  }

  const normalized = email.trim().toLowerCase()
  const emailRegex = /^[^\s@]+@[^\s@]+\.[^\s@]+$/
  if (!emailRegex.test(normalized)) {
    return res.status(400).json({ message: "Geçerli bir e-posta adresi girin." })
  }

  const subscribers = readSubscribers()

  if (subscribers.some((s) => s.email === normalized)) {
    return res.json({ message: "Bu e-posta zaten kayıtlı. Teşekkürler! 🎉" })
  }

  subscribers.push({ email: normalized, subscribedAt: new Date().toISOString() })
  saveSubscribers(subscribers)

  return res.status(201).json({
    message: "Aboneliğiniz alındı. Aramıza hoş geldiniz! 🎉",
    total: subscribers.length,
  })
}

/**
 * GET /store/newsletter
 * Abone sayısını döndürür (önizleme/istatistik amaçlı).
 */
export const GET = async (req: MedusaRequest, res: MedusaResponse) => {
  const subscribers = readSubscribers()
  return res.json({ total: subscribers.length })
}
