<?php

/**
 * @generate-class-entries
 * @undocumentable
 */

function test1(): void {}

function test2(string $str = ""): string {}

final class TaskManager
{
    private int $workerCount = 2;
    private ?Closure $handler = null;

    public function __construct(int $workers = 2) {}

    public function getWorkerCount(): int {}
    public function executeFunction(Closure $handler): void{}

    public function start() : bool {}
    public function shutdown() : bool {}

    public function addFunction(Closure $handler): void {}
    public function run(mixed $data): bool {}
}