import type { Metadata } from "next";
import "./globals.css";

export const metadata: Metadata = {
  title: "ANCHOR — Port GNSS Integrity",
  description:
    "Galileo + AIS + Sentinel-1 early-warning for European ports",
};

export default function RootLayout({
  children,
}: Readonly<{
  children: React.ReactNode;
}>) {
  return (
    <html lang="en">
      <body>{children}</body>
    </html>
  );
}
