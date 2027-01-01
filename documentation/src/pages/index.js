import React from 'react';
import Link from '@docusaurus/Link';
import Layout from '@theme/Layout';
import useBaseUrl from '@docusaurus/useBaseUrl';
import styles from './index.module.css';
import HomepageFeatures from '../components/HomepageFeatures';

const GALLERY = [
  ['rain_wet', 'Weather', 'docs/eng/weather'],
  ['vegetation', 'Vegetation', 'docs/eng/vegetation'],
  ['materials_pbr', 'Materials and HDR', 'docs/eng/rendering'],
  ['dynamic_lights', 'Dynamic light', 'docs/eng/rendering'],
  ['pbr_room', 'PBR materials', 'docs/eng/pbr_test_map'],
  ['demo_featureful', 'Demo maps', 'docs/eng/example_maps'],
  ['parent', 'Objects which carry each other', 'docs/eng/parent_system'],
  ['monsters', 'All monsters', 'docs/eng/monsters'],
  ['explosion', 'Explosions', 'docs/eng/explosions_and_effects'],
  ['energy_wave', 'Energy wave', 'docs/eng/explosions_and_effects'],
  ['team_orders', 'A team which takes orders', 'docs/eng/soldier_ai'],
  ['story_hud', 'Story HUD', 'docs/eng/soldier_ai'],
  ['inventory', 'Inventory for mission objects', 'docs/eng/screen_texts'],
  ['keypad', 'Doors with a code', 'docs/eng/screen_texts'],
  ['note_page', 'Notes on paper', 'docs/eng/screen_texts'],
  ['video', 'Movies and radio', 'docs/eng/dialogues'],
  ['vehicle', 'PhysX vehicle', 'docs/eng/physics'],
  ['coop_exit', 'Cooperative games', 'docs/eng/cooperative_game'],
  ['tool_landscape_render', 'Landscape generator', 'docs/eng/tools/pxlandscape'],
  ['tool_pxfoliage', 'Vegetation editor', 'docs/eng/tools/pxfoliage'],
  ['tool_launcher', 'One launcher', 'docs/eng/tools/pxlauncher'],
  ['menu_settings', 'Main menu', 'docs/eng/html_menu'],
];

function Shot({name, title, to}) {
  return (
    <Link className={styles.shot} to={useBaseUrl(to)}>
      <img src={useBaseUrl(`/img/screens/${name}.jpg`)} alt={title} loading="lazy" />
      <span>{title}</span>
    </Link>
  );
}

export default function Home() {
  return (
    <Layout
      title="Game base and toolkit for Xash3D FWGS"
      description="FusionXT brings several Half-Life games and SDKs together in one game library for the Xash3D FWGS engine, with an improved renderer, physics and tools.">
      <header className={styles.hero}>
        <img className={styles.banner} src={useBaseUrl('/img/fusionxt_banner.png')} alt="FusionXT" />
        <p>
          A game base and toolkit for the Xash3D FWGS engine: several Half-Life games and SDKs in one game library,
          with an improved renderer, physics, and the compilers and editors to make new content.
        </p>
        <div className={styles.buttons}>
          <Link className="button button--primary button--lg" to="/docs/eng/intro">Get started</Link>
          <Link className="button button--secondary button--lg" to="/docs/eng/installation#builds">Download</Link>
          <Link className="button button--secondary button--lg" to="/docs/eng/features">All features</Link>
          <Link className="button button--secondary button--lg" href="https://github.com/hammermaps/FusionXT">GitHub</Link>
        </div>
        <p className={styles.note}>Version 1.0 Beta · 64-bit Linux and Windows</p>
      </header>
      <main>
        <HomepageFeatures />
        <section className="container margin-bottom--xl">
          <h2 className="text--center">Seen in the running game and its tools</h2>
          <div className={styles.gallery}>
            {GALLERY.map(([name, title, to]) => <Shot key={name} name={name} title={title} to={to} />)}
          </div>
        </section>
      </main>
    </Layout>
  );
}
