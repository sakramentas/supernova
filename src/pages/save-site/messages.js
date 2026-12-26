// SPDX-License-Identifier: MIT
//
// What to say when the head unit did not install a site app: [heading, explanation].
import { State } from '../shared/site-apps.js';

const PHOTO = 'A photo of this screen helps to repair it.';

export const failures = {
  [State.NO_SLOT]: [
    'There are eight sites on the home screen already',
    'That is the limit. Remove one of them on the Favorites tab to make room.',
  ],
  [State.DISK]: [
    'The app’s package could not be written',
    `The head unit may be out of space. Try again. ${PHOTO}`,
  ],
  [State.NO_INSTALLER]: [
    'This head unit did not answer as expected',
    `The function that installs apps was not found. ${PHOTO}`,
  ],
  [State.REFUSED]: [
    'The head unit turned the request down',
    'It may be busy with another installation, or its number of apps is full. Wait a minute and try again.',
  ],
  [State.ROLLED_BACK]: [
    'The head unit began to install and undid it',
    `Nothing in the car has changed. Try again. ${PHOTO}`,
  ],
  [State.BUSY]: ['Another installation is running', 'Wait a minute and try again.'],
  [State.NO_ANSWER]: [
    'The head unit did not say how it ended',
    'Look for the app on the home screen. If it is not there, restart the head unit before you try again.',
  ],
};

export const unknownFailure = ['Something went wrong', PHOTO];
