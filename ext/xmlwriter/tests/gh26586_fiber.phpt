--TEST--
GH-26586 (XMLWriter cannot be reopened while a write is suspended in another fiber)
--EXTENSIONS--
xmlwriter
--FILE--
<?php
class SuspendStream
{
    public $context;

    public function stream_open($path, $mode, $options, &$opened_path): bool { return true; }

    public function stream_write(string $data): int
    {
        if (Fiber::getCurrent()) {
            Fiber::suspend();
        }
        return strlen($data);
    }
}

stream_wrapper_register('suspend', SuspendStream::class);

function reopen(XMLWriter $writer): void
{
    foreach (['openUri' => ['php://memory'], 'openMemory' => []] as $method => $args) {
        try {
            var_dump($writer->$method(...$args));
        } catch (Error $e) {
            echo $e::class, ': ', $e->getMessage(), "\n";
        }
    }
}

$writer = new XMLWriter();
$writer->openUri('suspend://');

$write = function () use ($writer) {
    $writer->text('a');
    $writer->flush();
};
$first = new Fiber($write);
$second = new Fiber($write);
$first->start();
$second->start();

echo "-- both fibers are writing\n";
reopen($writer);

$first->resume();
var_dump($first->isTerminated(), $second->isTerminated());
echo "-- the second fiber is still writing\n";
reopen($writer);

$second->resume();
var_dump($second->isTerminated());
echo "-- nothing is writing\n";
reopen($writer);
?>
--EXPECT--
-- both fibers are writing
Error: Cannot reopen XMLWriter while it is writing
Error: Cannot reopen XMLWriter while it is writing
bool(true)
bool(false)
-- the second fiber is still writing
Error: Cannot reopen XMLWriter while it is writing
Error: Cannot reopen XMLWriter while it is writing
bool(true)
-- nothing is writing
bool(true)
bool(true)
