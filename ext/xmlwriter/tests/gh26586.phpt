--TEST--
GH-26586 (Use-after-free when XMLWriter is reopened while it writes to a user stream)
--EXTENSIONS--
xmlwriter
--FILE--
<?php
class ReopenStream
{
    public $context;
    public static ?Closure $callback = null;

    public function stream_open($path, $mode, $options, &$opened_path): bool { return true; }

    public function stream_write(string $data): int
    {
        $this->reopen('write');
        return strlen($data);
    }

    public function stream_close(): void
    {
        $this->reopen('close');
    }

    private function reopen(string $when): void
    {
        try {
            (self::$callback)();
        } catch (Error $e) {
            echo $when, ': ', $e->getMessage(), "\n";
        }
    }
}

stream_wrapper_register('reopen', ReopenStream::class);

function test(string $name, XMLWriter $writer): void
{
    foreach (['openUri' => ['php://memory'], 'openMemory' => []] as $method => $args) {
        echo "-- $name, $method()\n";
        ReopenStream::$callback = fn() => $writer->$method(...$args);
        $writer->writeElement('a', 'b');
        $writer->flush();
    }

    // Replacing the writer flushes and closes the old one.
    echo "-- $name, replaced\n";
    $writer->writeElement('a', 'b');
    var_dump($writer->openMemory());
    $writer->writeElement('c');
    var_dump($writer->outputMemory());
}

$writer = new XMLWriter();
$writer->openUri('reopen://');
test('openUri', $writer);
test('toUri', XMLWriter::toUri('reopen://'));
$stream = fopen('reopen://', 'w');
test('toStream', XMLWriter::toStream($stream));
ReopenStream::$callback = fn() => null;
?>
--EXPECT--
-- openUri, openUri()
write: Cannot reopen XMLWriter while it is writing
-- openUri, openMemory()
write: Cannot reopen XMLWriter while it is writing
-- openUri, replaced
write: Cannot reopen XMLWriter while it is writing
close: Cannot reopen XMLWriter while it is writing
bool(true)
string(4) "<c/>"
-- toUri, openUri()
write: Cannot reopen XMLWriter while it is writing
-- toUri, openMemory()
write: Cannot reopen XMLWriter while it is writing
-- toUri, replaced
write: Cannot reopen XMLWriter while it is writing
close: Cannot reopen XMLWriter while it is writing
bool(true)
string(4) "<c/>"
-- toStream, openUri()
write: Cannot reopen XMLWriter while it is writing
-- toStream, openMemory()
write: Cannot reopen XMLWriter while it is writing
-- toStream, replaced
write: Cannot reopen XMLWriter while it is writing
bool(true)
string(4) "<c/>"
