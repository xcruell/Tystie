#!/usr/bin/env node
import { readFile } from "node:fs/promises";

/** Documentation */
export class Counter {
    #count = 0;

    async load(path) {
        const text = await readFile(path, 'utf8');
        this.#count = text.split(/\r?\n/g).length; // lines
        return `There are ${this.#count}
lines`;
    }
}
