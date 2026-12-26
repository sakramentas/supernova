// SPDX-License-Identifier: MIT
//
// Checks for likely mistakes. Prettier decides how the code looks.
import js from '@eslint/js';
import globals from 'globals';

const VENDORED = ['src/pages/demos/{vue,preact,hooks,htm}.js'];

export default [
  { ignores: ['build/', 'deps/', 'out/', '**/node_modules/', ...VENDORED] },
  js.configs.recommended,
  {
    rules: {
      eqeqeq: ['error', 'always', { null: 'ignore' }],
      'no-empty': ['error', { allowEmptyCatch: true }],
      'no-unused-vars': [
        'error',
        { argsIgnorePattern: '^_', caughtErrors: 'none', ignoreRestSiblings: true },
      ],
      'no-var': 'error',
      'prefer-const': ['error', { destructuring: 'all' }],
    },
  },
  {
    files: ['src/pages/**/*.js'],
    languageOptions: { globals: { ...globals.browser, supernova: 'readonly' } },
  },
  {
    files: ['docs/examples/**/*.js'],
    languageOptions: { globals: globals.browser, sourceType: 'script' },
  },
  {
    // the player page is a classic script: such a page is on the screen sooner
    files: ['src/pages/media.js'],
    languageOptions: { sourceType: 'script' },
  },
  {
    files: ['src/runtime/**/*.js'],
    languageOptions: {
      // What QuickJS has by itself, what the engine adds, and what build.mjs fills in. Everything
      // else that a page can use is made by the runtime, so it has to be imported.
      globals: {
        atob: 'readonly',
        btoa: 'readonly',
        __native: 'readonly',
        SUPERNOVA_VERSION: 'readonly',
      },
    },
  },
  {
    files: ['**/*.mjs', 'src/runtime/build.mjs', 'tests/**/*.js'],
    languageOptions: { globals: globals.node },
  },
];
