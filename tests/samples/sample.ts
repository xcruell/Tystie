interface Point<T extends number = number> {
    readonly x: T;
    y?: T;
}

type Name = keyof Point | "other";

export function length(p: Point): number {
    // The distance to zero
    return Math.sqrt(p.x ** 2 + (p.y ?? 0) ** 2);
}

const names: Array<Name> = [`x`, 'y', "other"];
