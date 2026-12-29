--TEST--
GH-26586 (XMLWriter cannot be reopened when opening the new stream starts a write)
--EXTENSIONS--
xmlwriter
--FILE--
<?php
class OpenStream
{
    public $context;
    public static ?Fiber $fiber = null;
    public static bool $resumeOnClose = false;

    public function stream_open($path, $mode, $options, &$opened_path): bool
    {
        if ($path === 'open://second') {
            self::$fiber->start();
        }
        return true;
    }

    public function stream_write(string $data): int
    {
        if (Fiber::getCurrent()) {
            Fiber::suspend();
        }
        return strlen($data);
    }

    public function stream_close(): void
    {
        echo "close\n";
        if (self::$resumeOnClose) {
            self::$resumeOnClose = false;
            self::$fiber->resume();
        }
    }
}

stream_wrapper_register('open', OpenStream::class);

foreach ([false, true] as $resumeOnClose) {
    echo $resumeOnClose ? "-- write ends while the new stream is closed\n" : "-- write ends later\n";
    $writer = new XMLWriter();
    $writer->openUri('open://first');

    OpenStream::$resumeOnClose = $resumeOnClose;
    OpenStream::$fiber = new Fiber(function () use ($writer) {
        $writer->text('a');
        $writer->flush();
    });

    try {
        var_dump($writer->openUri('open://second'));
    } catch (Error $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }

    if (!$resumeOnClose) {
        OpenStream::$fiber->resume();
    }
    var_dump(OpenStream::$fiber->isTerminated());
    var_dump($writer->openMemory());
}
?>
--EXPECT--
-- write ends later
close
Error: Cannot reopen XMLWriter while it is writing
bool(true)
close
bool(true)
-- write ends while the new stream is closed
close
Error: Cannot reopen XMLWriter while it is writing
bool(true)
close
bool(true)
