// @ts-check
// Note: type annotations allow type checking and IDEs autocompletion

import { themes as prismThemes } from 'prism-react-renderer';

/** @type {import('@docusaurus/types').Config} */
const config = {
  title: 'FusionXT Documentation',
  tagline: 'Half-Life games and SDKs in one game base',
  url: 'https://hammermaps.github.io',
  baseUrl: '/PrimeXT-GM/',
  onBrokenLinks: 'throw',
  markdown: {
    hooks: {
      onBrokenMarkdownLinks: 'warn',
    },
  },
  favicon: 'img/favicon.ico?v=2',
  organizationName: 'hammermaps', // Usually your GitHub org/user name.
  projectName: 'PrimeXT-GM', // Usually your repo name.
  plugins: [],
  themes: [
    [
      require.resolve('@easyops-cn/docusaurus-search-local'),
      /** @type {import('@easyops-cn/docusaurus-search-local').PluginOptions} */
      ({
        // `hashed` is recommended as long-term-cache of index file is possible.
        hashed: true,
        language: ["en"],
      }),
    ],
  ],

  presets: [
    [
      'classic',
      /** @type {import('@docusaurus/preset-classic').Options} */
      ({
        docs: {
          sidebarPath: require.resolve('./sidebars.js'),
          editUrl: 'https://github.com/hammermaps/PrimeXT-GM/tree/master/documentation',
        },
        blog: {
          showReadingTime: true,
          editUrl: 'https://github.com/hammermaps/PrimeXT-GM/tree/master/documentation',
        },
        theme: {
          customCss: require.resolve('./src/css/custom.css'),
        },
        sitemap: {
          changefreq: 'daily',
          priority: 0.5,
          ignorePatterns: [
            '/PrimeXT-GM/search/**',
            '/PrimeXT-GM/blog/tags/**'
          ],
        },
      }),
    ],
  ],

  themeConfig:
    /** @type {import('@docusaurus/preset-classic').ThemeConfig} */
    ({
      navbar: {
        title: 'FusionXT',
        logo: {
          alt: 'FusionXT Logo',
          src: 'img/logo_256.png',
        },
        items: [
          {
            type: 'doc',
            docId: 'eng/intro',
            position: 'left',
            label: 'Documentation',
          },
          {
            href: 'https://github.com/hammermaps/PrimeXT-GM',
            label: 'GitHub',
            position: 'right',
          },
        ],
      },
      footer: {
        style: 'dark',
        links: [
          {
            title: 'FusionXT',
            items: [
              { label: 'Documentation', to: '/docs/eng/intro' },
              { label: 'Source code', href: 'https://github.com/hammermaps/PrimeXT-GM' },
              { label: 'Engine branch', href: 'https://github.com/hammermaps/xash3d-fwgs-gm' },
            ],
          },
          {
            title: 'Built on',
            items: [
              { label: 'PrimeXT', href: 'https://github.com/SNMetamorph/PrimeXT' },
              { label: 'Xash3D FWGS', href: 'https://github.com/FWGS/xash3d-fwgs' },
              { label: 'Half-Life Featureful', href: 'https://github.com/FreeSlave/halflife-featureful' },
            ],
          },
        ],
        copyright: `FusionXT is based on PrimeXT. Half-Life is a trademark of Valve; this project is not affiliated with Valve. Built with Docusaurus.`,
      },
      colorMode: {
        respectPrefersColorScheme: true,
      },
      prism: {
        theme: prismThemes.github,
        darkTheme: prismThemes.oneDark,
      },
      metadata: [
        { name: 'keywords', content: 'hlsdk, gamedev, programming, open source, half-life, xash3d, fwgs, goldsrc, sdk, opengl, physx, xashxt, modding, fusionxt, fusionxt' }
      ]
    }),
};

module.exports = config;
