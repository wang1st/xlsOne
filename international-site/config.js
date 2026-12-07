window.XLSONE_CONFIG = Object.freeze({
  apiBase: 'https://api.xlsone.com',
  customerPortal: 'https://customer-portal.paddle.com/cpl_01jf9na30n6c0s1esnsk3f6cpb',
  billing: {
    enabled: true,
    clientToken: 'live_660e28a086b4d110aaa558da9bc',
    monthly: { priceId: 'pri_01m62za09xh2ky5chjggyy9h2n', displayPrice: 'US$4.99' },
    yearly: { priceId: 'pri_01m62zc4eksrh6b09h6d4z2px7', displayPrice: 'US$39.99' }
  },
  // Public international-v1.2.1 release; checksums match the verified CI artifacts.
  downloads: [
  {
    "platform": "windows",
    "label": "Windows installer",
    "version": "1.2.1",
    "requirements": "Windows x64 \u00b7 Unsigned installer",
    "format": "MSI",
    "url": "https://github.com/wang1st/xlsOne/releases/download/international-v1.2.1/xlsone-1.2.1-windows-amd64.msi",
    "sha256": "8aca6754d1d4adea745833fe333449f5339f0799c80dffa87fea5955cf9adaa1",
    "bytes": 1884160,
    "verified": true
  },
  {
    "platform": "windows",
    "label": "Windows portable",
    "version": "1.2.1",
    "requirements": "Windows x64 \u00b7 Unsigned application",
    "format": "ZIP",
    "url": "https://github.com/wang1st/xlsOne/releases/download/international-v1.2.1/xlsone-1.2.1-windows-amd64.zip",
    "sha256": "7245a8868f6a299eca736a3739c59f661313820d4ac5729af76ebcb9e4bd01bb",
    "bytes": 1545319,
    "verified": true
  },
  {
    "platform": "macos",
    "label": "macOS universal",
    "version": "1.2.1",
    "requirements": "macOS 12+ \u00b7 Apple Silicon and Intel \u00b7 Not Apple-notarized",
    "format": "DMG",
    "url": "https://github.com/wang1st/xlsOne/releases/download/international-v1.2.1/xlsOne-1.2.1-macos-universal.dmg",
    "sha256": "e7d4507c7808ed5ae472eae67e65166f4e211146aa109efb8ec2cff07f44d122",
    "bytes": 2287438,
    "verified": true
  },
  {
    "platform": "linux",
    "label": "Linux x86_64 (amd64)",
    "version": "1.2.1",
    "requirements": "Debian-based Linux \u00b7 x86_64 (amd64)",
    "format": "DEB",
    "url": "https://github.com/wang1st/xlsOne/releases/download/international-v1.2.1/xlsOne-1.2.1-linux-amd64.deb",
    "sha256": "6050a8654328dfb1f0df6ba71ccde9ffe7d1a6a4c039ac2fb1f1a5c2fd921c4a",
    "bytes": 1302008,
    "verified": true
  },
  {
    "platform": "linux",
    "label": "Linux ARM64",
    "version": "1.2.1",
    "requirements": "Debian-based Linux \u00b7 ARM64 (aarch64)",
    "format": "DEB",
    "url": "https://github.com/wang1st/xlsOne/releases/download/international-v1.2.1/xlsOne-1.2.1-linux-arm64.deb",
    "sha256": "4a39965735df8b95f23354b54500a7be83f4daf5415fd1cc1e6531b37a6ee929",
    "bytes": 1255642,
    "verified": true
  }
]
});
