/*
    incbin.S - linked binary files in executable

    Copyright (C) 2025  Retro Rewind Team

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

	.rodata

	.globl banner4_3
	.balign 32
banner4_3:
	.incbin RRC_PACK_BANNER

#ifdef RRC_PACK_BANNER_WIDE
	.globl banner16_9
	.balign 32
banner16_9:
	.incbin RRC_PACK_BANNER_WIDE
#endif

#ifdef RRC_PACK_UI
	.globl rrc_ui_font
	.balign 32
rrc_ui_font:
	.incbin "../assets/ui_font/ui_font.bin"
#endif
