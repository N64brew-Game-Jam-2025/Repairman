#!/usr/bin/perl -w
use strict;
use warnings;

my $name_def = uc($ARGV[0]);
my $name_var = lc($ARGV[0]);
print "\#ifndef GAME_${name_def}_H\n";
print "\#define GAME_${name_def}_H\n\n";
print "\#include <libdragon.h>\n\n";

my @verts;
my @tris;

foreach (<STDIN>) {
    if (/^v (.+) (.+) (.+)$/) { push(@verts, [$1, $2, $3]); }
    if (/^f ([0-9]+).* ([0-9]+).* ([0-9]+).*/) { push(@tris, [$1 - 1, $2 - 1, $3 - 1]); }
}
my $verts_size = @verts;
my $tris_size = @tris;
print "\#define ${name_def}_VERTS $verts_size\n";
print "\#define ${name_def}_TRIS $tris_size\n\n";

print "const fm_vec3_t ${name_var}_verts[${verts_size}] = \{\n";
foreach my $vert (@verts) {
    print "\t\(fm_vec3_t\)\{\{@{[$vert->[0]]}f, @{[$vert->[1]]}f, @{[$vert->[2]]}f\}\}";
    if ($vert == $verts[$#verts]) { last }
    print ",\n";
}
print "\n\};\n\n";

print "const uint32_t ${name_var}_tris[${tris_size}][3] = \{\n";
foreach my $tri (@tris) {
    print "\t\{@{[$tri->[0]]}, @{[$tri->[1]]}, @{[$tri->[2]]}\}";
    if ($tri == $tris[$#tris]) { last }
    print ",\n";
}
print "\n\};\n\n";

print "\#endif\n";
