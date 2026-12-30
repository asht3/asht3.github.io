import test from 'node:test';
import assert from 'node:assert/strict';
import { Chip8Manager } from '../js/chip8Manager.js';

function createManager() {
    return Object.create(Chip8Manager.prototype);
}

test('CHIP-8 key mapping covers all sixteen keys', () => {
    const manager = createManager();

    const expected = {
        '1': 0x1, '2': 0x2, '3': 0x3, '4': 0xC,
        'q': 0x4, 'w': 0x5, 'e': 0x6, 'r': 0xD,
        'a': 0x7, 's': 0x8, 'd': 0x9, 'f': 0xE,
        'z': 0xA, 'x': 0x0, 'c': 0xB, 'v': 0xF
    };

    for (const [key, value] of Object.entries(expected)) {
        assert.equal(manager.getKeyMap(key), value);
        assert.equal(manager.getKeyMap(key.toUpperCase()), value);
    }
});

test('CHIP-8 unmapped and non-string keys are ignored', () => {
    const manager = createManager();

    assert.equal(manager.getKeyMap('Enter'), -1);
    assert.equal(manager.getKeyMap(' '), -1);
    assert.equal(manager.getKeyMap(null), -1);
    assert.equal(manager.getKeyMap(undefined), -1);
});

test('CHIP-8 status update is safe when its status element is absent', () => {
    const manager = createManager();
    globalThis.document = {
        getElementById() {
            return null;
        }
    };

    assert.doesNotThrow(() => manager.updateStatus('READY'));
    delete globalThis.document;
});

test('CHIP-8 emulation loop stops safely without an instance', () => {
    const manager = createManager();
    manager.isRunning = true;
    manager.isPaused = false;
    manager.instance = null;

    assert.doesNotThrow(() => manager.emulationLoop());
});
