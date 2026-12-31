import test from 'node:test';
import assert from 'node:assert/strict';
import { MastermindManager } from '../js/mastermindManager.js';

function createManager() {
    return Object.create(MastermindManager.prototype);
}

test('Mastermind reports an exact-match win', () => {
    const manager = createManager();
    assert.deepEqual(manager.calculateFeedback([1, 2, 3, 4], [1, 2, 3, 4]), {
        correct: 4,
        misplaced: 0
    });
});

test('Mastermind reports misplaced digits without counting exact matches twice', () => {
    const manager = createManager();
    assert.deepEqual(manager.calculateFeedback([1, 1, 2, 3], [1, 3, 1, 4]), {
        correct: 1,
        misplaced: 2
    });
});

test('Mastermind handles repeated digits with no overcount', () => {
    const manager = createManager();
    assert.deepEqual(manager.calculateFeedback([1, 1, 1, 1], [1, 2, 3, 4]), {
        correct: 1,
        misplaced: 0
    });
});

test('Mastermind invalid inputs return a neutral feedback result', () => {
    const manager = createManager();
    const invalidCases = [
        [null, [1, 2, 3, 4]],
        [[1, 2, 3], [1, 2, 3, 4]],
        [[1, 2, 3, 4], null],
        [[1, 2, 3, 4], [1, 2, 3]]
    ];

    for (const [guess, secret] of invalidCases) {
        assert.deepEqual(manager.calculateFeedback(guess, secret), {
            correct: 0,
            misplaced: 0
        });
    }
});

test('Mastermind luminance helper chooses readable foreground colors', () => {
    const manager = createManager();
    assert.equal(manager.getTextColorForBackground('#ffffff'), '#000000');
    assert.equal(manager.getTextColorForBackground('#000000'), '#ffffff');
});
