# WIMU

**Modern alışverişin yeni dili.** WIMU, Türkçe arayüzlü bir e-ticaret mağazası projesidir: Next.js ile yazılmış bir vitrin ve arkasında Medusa ile çalışan bir yönetim paneli.

![WIMU ana sayfası](docs/ana-sayfa.jpg)

> Proje geliştirme aşamasındadır. Görsellerdeki ürünler örnek veridir.

## Özellikler

- Ürünler, kategoriler ve koleksiyonlar; beden ve renge göre filtreleme
- Sepet, indirim kodu ve adım adım ödeme akışı
- Müşteri hesabı: sipariş geçmişi, adresler, profil
- Bülten aboneliği
- İsteğe bağlı Stripe ödemesi (anahtar girilince devreye girer)
- Ürün, sipariş ve stok yönetimi için admin paneli

![WIMU mağaza sayfası](docs/magaza.jpg)

## Teknolojiler

| Katman | Kullanılan |
| --- | --- |
| Vitrin | Next.js 15, React 19, TypeScript, Tailwind CSS |
| Backend | Medusa 2.18, Node.js |
| Veritabanı | PostgreSQL |
| Ödeme | Stripe (isteğe bağlı) |

## WIMU'ya özel olanlar

Proje, [Medusa DTC Starter](https://github.com/medusajs/dtc-starter) şablonu üzerine kuruludur. Şablonun üzerine eklenenler:

- WIMU marka kimliği ve yeniden tasarlanan ana sayfa, menü, alt bilgi ve mağaza sayfaları
- Türkçe arayüz metinleri (çeviri sürüyor)
- Bülten aboneliği için backend uç noktası ve form
- Yerelde PostgreSQL kurmadan çalışan gömülü veritabanı ve tek komutluk `start.sh`

## Kurulum

Gerekenler: Linux (x64) ve Node.js 20 veya üzeri. Komutları root olmayan bir kullanıcıyla çalıştır.

**1. Bağımlılıkları kur**

```bash
git clone https://github.com/ktahayasin317/WIMU-Store.git
cd WIMU-Store
(cd .infra/db && npm ci)
(cd wimu && npm ci)
```

**2. Ayar dosyalarını oluştur**

```bash
cp wimu/.env.local.example wimu/.env.local
cp wimu/apps/backend/.env.template wimu/apps/backend/.env
```

- `wimu/.env.local` içinde `WIMU_DB_PASSWORD` için bir şifre belirle (yalnızca harf ve rakam).
- `wimu/apps/backend/.env` içinde `DATABASE_URL=postgres://medusa:SIFREN@127.0.0.1:5432/medusa` yaz; `JWT_SECRET` ve `COOKIE_SECRET` değerlerini rastgele değerlerle değiştir.

**3. Veritabanını başlat** (bu terminal açık kalsın)

```bash
set -a; . wimu/.env.local; set +a
node .infra/db/start-db.js
```

**4. İkinci terminalde tabloları ve admin kullanıcısını oluştur**

```bash
cd wimu/apps/backend
npx medusa db:migrate
npx medusa user -e SENIN_EPOSTAN -p GUCLU_BIR_SIFRE
npx medusa develop
```

**5. Admin panelinde (http://localhost:9000/app) iki ayar yap**

- Settings > Regions: Türkiye'yi içeren bir bölge ekle. Mağaza varsayılan olarak `tr` bölgesini açar. Bölge eklemeden denemek için `.env.local` dosyasına `NEXT_PUBLIC_DEFAULT_REGION=de` yaz.
- Settings > Publishable API Keys: anahtarı kopyalayıp `wimu/.env.local` içindeki `NEXT_PUBLIC_MEDUSA_PUBLISHABLE_KEY` alanına yaz.

**6. Mağazayı aç**

```bash
cd wimu
./start.sh          # başlat
./start.sh status   # durumu gör
./start.sh stop     # durdur
```

Mağaza http://localhost:8000 adresinde açılır. İlk kurulumdan sonra yalnızca bu adım yeterlidir.

## English

WIMU is a Turkish-language e-commerce store in development, built with Next.js 15 and Medusa 2 on top of the [Medusa DTC Starter](https://github.com/medusajs/dtc-starter). It adds WIMU's own branding and redesigned storefront pages, a newsletter endpoint, and an embedded PostgreSQL setup that runs locally with a single script. Products shown in the screenshots are sample data.

## Lisans

MIT. Ayrıntılar: [wimu/LICENSE](wimu/LICENSE).
