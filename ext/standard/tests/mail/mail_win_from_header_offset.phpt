--TEST--
mail() on Windows: the From header is found correctly when the headers contain bare line feeds
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) !== 'WIN') {
    die('skip windows only test');
}
if (!function_exists('proc_open')) {
    die('skip proc_open() is required');
}
?>
--INI--
SMTP=127.0.0.1
sendmail_from=
--FILE--
<?php

/* Minimal one-shot SMTP server on the loopback interface. For every
 * connection it records the MAIL FROM command and prints them as JSON once all
 * connections were handled. */
$server_code = <<<'CODE'
$server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
if (!$server) {
    fwrite(STDERR, "listen failed: $errstr\n");
    exit(1);
}
fwrite(STDOUT, (int) substr(strrchr(stream_socket_get_name($server, false), ':'), 1) . "\n");
fflush(STDOUT);

$results = [];
for ($i = 0; $i < 4; $i++) {
    $conn = @stream_socket_accept($server, 30);
    if (!$conn) {
        break;
    }
    stream_set_timeout($conn, 30);
    fwrite($conn, "220 test ESMTP\r\n");
    $mail_from = null;
    $in_data = false;
    while (($line = fgets($conn)) !== false) {
        if ($in_data) {
            if ($line === ".\r\n") {
                $in_data = false;
                fwrite($conn, "250 queued\r\n");
            }
            continue;
        }
        $command = rtrim($line, "\r\n");
        $verb = strtoupper(strtok($command, ' '));
        if ($verb === 'MAIL') {
            $mail_from = $command;
        }
        if ($verb === 'DATA') {
            $in_data = true;
            fwrite($conn, "354 go ahead\r\n");
        } elseif ($verb === 'QUIT') {
            fwrite($conn, "221 bye\r\n");
            break;
        } else {
            fwrite($conn, "250 ok\r\n");
        }
    }
    fclose($conn);
    $results[] = $mail_from;
}
echo json_encode($results, JSON_INVALID_UTF8_SUBSTITUTE), "\n";
CODE;

$proc = proc_open(
    [PHP_BINARY, '-n', '-d', 'display_errors=0', '-r', $server_code],
    [1 => ['pipe', 'w'], 2 => ['pipe', 'w']],
    $pipes
);
$port = (int) fgets($pipes[1]);
if (!$port) {
    die('Failed to start the test SMTP server: ' . stream_get_contents($pipes[2]));
}
ini_set('smtp_port', (string) $port);

/* The envelope sender is taken from the From header, since sendmail_from is
 * empty. Bare line feeds in the headers used to shift the position of the
 * value, which then lost its first characters or even read past the end of the
 * headers. */
$cases = [
    'CRLF' => "X-A: a\r\nX-B: b\r\nFrom: sender@example.com",
    'bare LF' => "X-A: a\nX-B: b\nX-C: c\nFrom: sender@example.com",
    'bare LF, case kept' => "X-A: a\nFROM: Sender@Example.com",
    'bare LF, short value' => str_repeat("X: y\n", 50) . "From: a@b",
];
foreach ($cases as $name => $headers) {
    echo $name, ': ';
    var_dump(mail('to@example.com', 'subject', 'message', $headers));
}

foreach (json_decode(stream_get_contents($pipes[1]), true) as $mail_from) {
    echo $mail_from, "\n";
}

fclose($pipes[1]);
fclose($pipes[2]);
proc_close($proc);
?>
--EXPECT--
CRLF: bool(true)
bare LF: bool(true)
bare LF, case kept: bool(true)
bare LF, short value: bool(true)
MAIL FROM:<sender@example.com>
MAIL FROM:<sender@example.com>
MAIL FROM:<Sender@Example.com>
MAIL FROM:<a@b>
