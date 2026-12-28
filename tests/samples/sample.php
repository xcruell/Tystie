<?php
declare(strict_types=1);

/** Documentation */
final class Point
{
    public function __construct(private int $x = 0) {}

    public function text(): string
    {
        // Double quotes contain variables
        return "x is {$this->x}" . 'plain';
    }
}
?>
<p class="after"><?= (new Point(5))->text() ?></p>
