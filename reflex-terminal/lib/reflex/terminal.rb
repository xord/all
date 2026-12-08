require 'xot/util'
require 'xot/const_symbol_accessor'
require 'xot/universal_accessor'
require 'reflex-terminal/ext'


module Reflex


  class Terminal

    PALETTE_RANGE      = (0..(COLOR_PALETTE_LAST - COLOR_PALETTE_FIRST)).freeze

    HISTORY_CHUNK_SIZE = 500

    def initialize(
      columns = 80, rows = 24,
      # a memory budget rather than a line count: how many lines fit
      # depends on how wide the terminal is. 0 keeps no scrollback
      scrollback_bytes: 8 * 1024 * 1024)

      initialize! columns, rows, scrollback_bytes
    end

    def resize(
      columns, rows,
        cell_width: 8,   cell_height: 16,
      screen_width: 0, screen_height: 0)

      resize! columns, rows, cell_width, cell_height, screen_width, screen_height
    end

    # Starts a child process on a new pseudo terminal.
    #
    # Follows the Kernel#spawn convention: a leading hash sets environment
    # variables (a nil value removes one), a single string runs via the
    # shell (so quoting and pipes work), and multiple arguments exec
    # directly. Of the options of Kernel#spawn, only chdir is supported.
    #
    # @param [String] chdir the directory the child starts in, the current
    #   one of this process if nil
    #
    # @return [self] self
    #
    def spawn(*args, chdir: nil)
      envs = args.first.is_a?(Hash) ? args.shift : {}
      args = args.compact
      args = shell_command(args.first) if args.size == 1
      spawn! args, chdir&.to_s, envs
    end

    const_symbol_accessor :option_as_alt, **{
      off:   OPTION_AS_ALT_OFF,
      on:    OPTION_AS_ALT_ON,
      left:  OPTION_AS_ALT_LEFT,
      right: OPTION_AS_ALT_RIGHT
    }

    def default_foreground_color=(color)
      set_or_clear_default_color COLOR_FOREGROUND, color
    end

    def default_background_color=(color)
      set_or_clear_default_color COLOR_BACKGROUND, color
    end

    def default_cursor_color=(color)
      set_or_clear_default_color COLOR_CURSOR, color
    end

    def set_default_palette(index, color)
      Array(index).each do |i|
        set_or_clear_default_color to_palette_index(i), color
      end
    end

    def default_foreground_color()      = get_default_color! COLOR_FOREGROUND

    def default_background_color()      = get_default_color! COLOR_BACKGROUND

    def     default_cursor_color()      = get_default_color! COLOR_CURSOR

    def          default_palette(index) = get_default_color! to_palette_index(index)

    def         foreground_color()      =         get_color! COLOR_FOREGROUND

    def         background_color()      =         get_color! COLOR_BACKGROUND

    def             cursor_color()      =         get_color! COLOR_CURSOR

    def                  palette(index) =         get_color! to_palette_index(index)

    universal_accessor :default_foreground_color, :default_background_color,
      :default_cursor_color

    # Yields each line of all the text: the scrollback, oldest first, and
    # then the active screen, as each_history_line and each_active_line do.
    #
    # There is no array of them, as the scrollback can hold far more than
    # fits in memory.
    #
    # @param include_trailing_blank_lines [Boolean] whether to yield the
    #   blank rows at the end of the active screen, under what is written
    #
    # @yield [line] a row, without its trailing spaces and without a
    #   newline of its own
    #
    # @return [Enumerator] when no block is given
    #
    def each_line(include_trailing_blank_lines: false, &block)
      return enum_for __method__, include_trailing_blank_lines: include_trailing_blank_lines unless
        block
      each_history_line(&block)
      each_active_line(include_trailing_blank_lines: include_trailing_blank_lines, &block)
    end

    # Yields each line of the active screen: the rows after the scrollback,
    # where what is written goes, as it is now, with no update, and
    # wherever the viewport is scrolled to.
    #
    # @param include_trailing_blank_lines [Boolean] whether to yield the
    #   blank rows at the end, under what is written, for all the rows
    #
    # @yield [line] a row, without its trailing spaces and without a
    #   newline of its own
    #
    # @return [Enumerator] when no block is given
    #
    def each_active_line(include_trailing_blank_lines: false, &block)
      return enum_for __method__, include_trailing_blank_lines: include_trailing_blank_lines unless
        block
      trim_trailing_blank_lines(get_active_lines!, include_trailing_blank_lines).each(&block)
      self
    end

    # @return [Array<String>] the lines of the active screen
    #
    # @see #each_active_line
    #
    def active_lines(include_trailing_blank_lines: false)
      each_active_line(include_trailing_blank_lines: include_trailing_blank_lines).to_a
    end

    # Yields each line of the viewport: the rows shown where it is scrolled
    # to by scroll_to and scroll_by, of the scrollback while scrolled back,
    # as they were at the last update.
    #
    # @param include_trailing_blank_lines [Boolean] whether to yield the
    #   blank rows at the end, for all the rows
    #
    # @yield [line] a row, without its trailing spaces and without a
    #   newline of its own
    #
    # @return [Enumerator] when no block is given
    #
    def each_viewport_line(include_trailing_blank_lines: false, &block)
      return enum_for __method__, include_trailing_blank_lines: include_trailing_blank_lines unless
        block
      trim_trailing_blank_lines(get_viewport_lines!, include_trailing_blank_lines).each(&block)
      self
    end

    # @return [Array<String>] the lines of the viewport
    #
    # @see #each_viewport_line
    #
    def viewport_lines(include_trailing_blank_lines: false)
      each_viewport_line(include_trailing_blank_lines: include_trailing_blank_lines).to_a
    end

    # Yields each line of the scrollback, oldest first.
    #
    # The history is walked in chunks rather than handed over at once,
    # since it can hold far more than fits in memory.
    #
    # @yield [line] a line of the history, without its trailing spaces
    #
    # @return [Enumerator] when no block is given
    #
    def each_history_line(&block)
      return enum_for __method__ unless block
      (0...history_rows).step HISTORY_CHUNK_SIZE do |row|
        get_history_lines!(row, HISTORY_CHUNK_SIZE).each(&block)
      end
      self
    end

    # Yields each style span of the viewport.
    #
    # @yield [x, y, width, text, fg, bg, ul, flags] a run of cells sharing
    #   the same style; x, y and width are in cells, and fg/bg are
    #   0xRRGGBB or nil for the terminal's default color. ul is the
    #   underline color (SGR 58), 0xRRGGBB or nil to draw with fg
    #
    # @return [Enumerator] when no block is given
    #
    def each_span(&block)
      return enum_for __method__ unless block
      each_span!(&block)
    end

    private

    def shell_command(command)
      if Xot.win32?
        [ENV['COMSPEC'] || 'cmd.exe', '/c', command]
      else
        ['/bin/sh', '-c', command]
      end
    end

    def set_or_clear_default_color(index, color)
      if color
        set_default_color! index, color
      else
        clear_default_color! index
      end
    end

    def to_palette_index(index)
      raise IndexError, "palette index out of range: #{index}" unless
        PALETTE_RANGE.include? index
      COLOR_PALETTE_FIRST + index
    end

    # The lines with the blank ones at the end, or with none of them.
    #
    def trim_trailing_blank_lines(lines, include_trailing_blank_lines)
      return lines if include_trailing_blank_lines
      last = lines.rindex {!_1.empty?}
      last ? lines[0..last] : []
    end

  end# Terminal


end# Reflex
