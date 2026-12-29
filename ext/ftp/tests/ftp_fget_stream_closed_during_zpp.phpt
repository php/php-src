--TEST--
ftp_fget() and ftp_nb_fget() must not UAF when stream is closed during ZPP
--EXTENSIONS--
ftp
pcntl
--FILE--
<?php
require 'server.inc';

class CloseStream {
    public function __construct(private $stream) {}

    public function __toString(): string {
        fclose($this->stream);
        return 'a story.txt';
    }
}

$ftp = ftp_connect('127.0.0.1', $port);
if (!$ftp) die("Couldn't connect to the server");

if (!ftp_login($ftp, 'user', 'pass')) die("Couldn't login");

foreach (['ftp_fget', 'ftp_nb_fget'] as $fn) {
    $fp = fopen('php://memory', 'w+');
    try {
        $fn($ftp, $fp, new CloseStream($fp));
        echo "$fn: NO ERROR\n";
    } catch (TypeError $e) {
        echo "$fn: ", $e->getMessage(), "\n";
    }
}

ftp_close($ftp);
?>
--EXPECT--
ftp_fget: ftp_fget(): Argument #2 ($stream) must be an open stream resource
ftp_nb_fget: ftp_nb_fget(): Argument #2 ($stream) must be an open stream resource
