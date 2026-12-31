import React from 'react';
import clsx from 'clsx';
import useBaseUrl from '@docusaurus/useBaseUrl';
import styles from './HomepageFeatures.module.css';

const FeatureList = [
  {
    title: 'Open Source',
    path: '/img/osi_standard_logo.png',
    description: (
      <>
        FusionXT is an open source project, everyone can take part in its development.
        It is free and available for all.
      </>
    ),
  },
  {
    title: 'Most Functional Toolkit',
    path: '/img/terminal_logo.png',
    description: (
      <>
        Several Half-Life games and SDKs in one game library,
        with improved graphics, higher limits, physics and tools.
      </>
    ),
  },
  {
    title: 'Crossplatform',
    path: '/img/crossplatform_logo.png',
    description: (
      <>
        You can develop your mod not only for one specific platform.
        Available for 64-bit Windows and Linux.
      </>
    ),
  },
];

function Feature({path, title, description}) {
  return (
    <div className={clsx('col col--4')}>
      <div className="text--center">
        <img className={styles.featurePicture} src={useBaseUrl(path)} alt={title} />
      </div>
      <div className="text--center padding-horiz--md">
        <h3>{title}</h3>
        <p>{description}</p>
      </div>
    </div>
  );
}

export default function HomepageFeatures() {
  return (
    <section className={styles.features}>
      <div className="container">
        <div className="row">
          {FeatureList.map((props, idx) => (
            <Feature key={idx} {...props} />
          ))}
        </div>
      </div>
    </section>
  );
}
