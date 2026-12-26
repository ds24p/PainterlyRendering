import { readFileSync, writeFileSync } from 'node:fs';

const [shaderPath, datasetPath, referencePath, fixturePath] = process.argv.slice(2);
const original = readFileSync(shaderPath, 'utf8');
const start = original.indexOf('float colorAmount(');
const end = original.indexOf('float length2(', start);
if (start < 0 || end < 0 || !original.slice(start, end).includes('float calcLightAmount(')) {
  throw new Error('Cannot locate original GLSL lighting functions');
}

// Keep the original function bodies. The adapter supplies the uniforms Three.js
// would upload, including its pre-negation direction convention.
writeFileSync(referencePath, `#version 450
#define MAX_DIR_LIGHTS 9
layout(local_size_x = 1) in;
layout(set = 0, binding = 0, std430) readonly buffer Input { vec4 inputs[]; };
layout(set = 0, binding = 1, std430) writeonly buffer Output { vec4 results[]; };
vec3 ambientLightColor, cameraPosition;
vec3 directionalLightDirection[MAX_DIR_LIGHTS], directionalLightColor[MAX_DIR_LIGHTS];
float specularIntensity, specularPower;
${original.slice(start, end)}
void main() {
    uint sampleIndex = gl_GlobalInvocationID.x;
    uint first = sampleIndex * 24;
    ambientLightColor = inputs[first].xyz;
    cameraPosition = inputs[first + 1].xyz;
    vec3 position = inputs[first + 2].xyz;
    vec3 normal = normalize(inputs[first + 3].xyz);
    vec3 baseColor = inputs[first + 4].xyz;
    specularIntensity = inputs[first + 5].x;
    specularPower = inputs[first + 5].y;
    for (int i = 0; i < MAX_DIR_LIGHTS; ++i) {
        directionalLightDirection[i] = -inputs[first + 6 + 2 * i].xyz;
        directionalLightColor[i] = inputs[first + 7 + 2 * i].xyz;
    }
    vec3 diffuse, specular;
    calcLight(position, normal, diffuse, specular);
    results[sampleIndex * 3] = vec4(diffuse, calcLightAmount(position, normal));
    results[sampleIndex * 3 + 1] = vec4(specular, colorAmount(specular));
    results[sampleIndex * 3 + 2] = vec4(baseColor * (diffuse + specular), 0);
}
`);

const { scene, layers: [layer] } = JSON.parse(readFileSync(datasetPath, 'utf8'));
if (scene.object.position.join() !== '0,0,0' ||
    scene.object.quaternion.join() !== '0,0,0,1' ||
    scene.object.scale.join() !== '1,1,1' || layer.objectTexture !== null ||
    scene.keyLights.length !== 3 ||
    [layer.positions, layer.normals, layer.colours].some(rows => rows.length !== layer.nStrokes)) {
  throw new Error('Expected the identity-transformed, vertex-colored sphere-v1 fixture');
}
const header = [
  scene.ambient, ...scene.keyLights.flat(), ...scene.camera.position,
  layer.specularIntensity, layer.specularPower, layer.nStrokes,
];
const samples = layer.positions.map((position, i) =>
  [...position, ...layer.normals[i], ...layer.colours[i]].join(' '));
writeFileSync(fixturePath, [header.join(' '), ...samples, ''].join('\n'));
