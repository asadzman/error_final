vim.g.disable_autoformat = false
vim.api.nvim_create_autocmd("FileType", {
	pattern = "cpp",
	callback = function(ev)
		vim.b[ev.buf].disable_autoformat = false
	end,
})
