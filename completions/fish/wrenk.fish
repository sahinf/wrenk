function __wrenk_outputs
    command wrenk power-info 2>/dev/null | string replace -r ':.*' ''
    echo '*'
end

function __wrenk_run_flags
    echo --primaries
    echo --tf
    echo --luminances
    echo --max-cll
    echo --max-fall
    echo --icc
    echo --help
end

complete -c wrenk -f
complete -c wrenk -n '__fish_use_subcommand' -a 'power' -d 'turn an output on, off, or toggle it'
complete -c wrenk -n '__fish_use_subcommand' -a 'brightness' -d 'set absolute or relative brightness'
complete -c wrenk -n '__fish_use_subcommand' -a 'power-info' -d 'show power and brightness state'
complete -c wrenk -n '__fish_use_subcommand' -a 'info' -d 'show color image description'
complete -c wrenk -n '__fish_use_subcommand' -a 'features' -d 'list supported color capabilities'
complete -c wrenk -n '__fish_use_subcommand' -a 'icc' -d 'dump ICC profile for an output'
complete -c wrenk -n '__fish_use_subcommand' -a 'run' -d 'launch a command with the color shim'
complete -c wrenk -n '__fish_use_subcommand' -a 'test' -d 'run color conformance tests'
complete -c wrenk -n '__fish_use_subcommand' -a 'help' -d 'show this help'

complete -c wrenk -n '__fish_seen_subcommand_from power' -a 'on off toggle'
complete -c wrenk -n '__fish_seen_subcommand_from power' -n '__fish_is_nth_token 3' -a '(__wrenk_outputs)'

complete -c wrenk -n '__fish_seen_subcommand_from brightness' -n '__fish_is_nth_token 3' -a '(__wrenk_outputs)'

complete -c wrenk -n '__fish_seen_subcommand_from power-info' -n '__fish_is_nth_token 3' -a '(__wrenk_outputs)'
complete -c wrenk -n '__fish_seen_subcommand_from power' -l except -a '(__wrenk_outputs)'
complete -c wrenk -n '__fish_seen_subcommand_from brightness' -l except -a '(__wrenk_outputs)'
complete -c wrenk -n '__fish_seen_subcommand_from power-info' -l except -a '(__wrenk_outputs)'
complete -c wrenk -n '__fish_seen_subcommand_from info' -n '__fish_is_nth_token 3' -a '(__wrenk_outputs)'
complete -c wrenk -n '__fish_seen_subcommand_from icc' -n '__fish_is_nth_token 3' -a '(__wrenk_outputs)'

complete -c wrenk -n '__fish_seen_subcommand_from run' -l primaries -a 'srgb bt2020 display_p3 adobe_rgb'
complete -c wrenk -n '__fish_seen_subcommand_from run' -l tf -a 'bt1886 gamma22 gamma28 st240 ext_linear log_100 log_316 xvycc srgb ext_srgb st2084_pq st428 hlg compound_power_2_4'
complete -c wrenk -n '__fish_seen_subcommand_from run' -l luminances
complete -c wrenk -n '__fish_seen_subcommand_from run' -l icc -F
complete -c wrenk -n '__fish_seen_subcommand_from run' -l help
