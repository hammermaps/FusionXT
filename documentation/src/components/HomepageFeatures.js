import React from 'react';
import styles from './HomepageFeatures.module.css';

const FeatureList = [
  {
    title: 'One game base',
    description: 'Maps, monsters, weapons and map entities of several Half-Life games and SDKs work together. '
      + 'Mappers do not have to pick one and give up the others.',
  },
  {
    title: 'A modern picture and physics',
    description: 'HDR light, materials, shadows, vegetation, weather and effects, PhysX physics and a map format '
      + 'for large worlds.',
  },
  {
    title: 'Story and cooperative play',
    description: 'Objectives, radio calls, a team which follows orders, keypads and notes, and cooperative play '
      + 'with checkpoints, survival and level changes which keep the equipment.',
  },
  {
    title: 'Tools and data',
    description: 'Compilers, editors for landscapes, vegetation and models, and game data in JSON files which can be '
      + 'changed without code.',
  },
];

export default function HomepageFeatures() {
  return (
    <section className={styles.features}>
      <div className="container">
        <div className="row">
          {FeatureList.map(({title, description}) => (
            <div key={title} className="col col--3">
              <div className={styles.card}>
                <h3>{title}</h3>
                <p>{description}</p>
              </div>
            </div>
          ))}
        </div>
      </div>
    </section>
  );
}
