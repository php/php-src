--TEST--
GH-26585 (Use-after-free when the stream is closed while fprintf(), vfprintf() or fputcsv() converts a value)
--FILE--
<?php
class CloseStream
{
    public function __construct(private $stream) {}

    public function __toString(): string
    {
        fclose($this->stream);
        return 'x';
    }
}

$functions = [
    'fprintf' => fn($stream, $value) => fprintf($stream, '%s %s', $value, 'y'),
    'vfprintf' => fn($stream, $value) => vfprintf($stream, '%s %s', [$value, 'y']),
    'fputcsv' => fn($stream, $value) => fputcsv($stream, [$value, 'y'], escape: ''),
];

foreach ($functions as $function) {
    $stream = fopen('php://memory', 'w');
    try {
        $function($stream, new CloseStream($stream));
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
fprintf(): supplied resource is not a valid stream resource
vfprintf(): supplied resource is not a valid stream resource
fputcsv(): supplied resource is not a valid stream resource
