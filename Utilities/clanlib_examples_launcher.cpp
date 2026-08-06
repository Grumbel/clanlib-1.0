/*
**  ClanLib examples launcher — big-button grid; click to launch
*/
#include <ClanLib/core.h>
#include <ClanLib/application.h>
#include <ClanLib/display.h>
#include <ClanLib/gl.h>
#include <ClanLib/gui.h>
#include <ClanLib/guistylesilver.h>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#ifndef WIN32
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

class ExamplesLauncher;

// One click target per example so each big button launches directly.
class ExampleButton
{
public:
	ExampleButton(ExamplesLauncher *owner, int index, CL_Button *button)
		: owner(owner), index(index), button(button)
	{
		slot = button->sig_clicked().connect(this, &ExampleButton::on_click);
	}

	void on_click();

	void set_position(const CL_Rect &r) { button->set_position(r); }
	void show(bool v) { button->show(v); }

private:
	ExamplesLauncher *owner;
	int index;
	CL_Button *button;
	CL_Slot slot;
};

class ExamplesLauncher : public CL_ClanApplication
{
public:
	friend class ExampleButton;

	int main(int argc, char **argv)
	{
		CL_ConsoleWindow console("ClanLib Examples");
		console.redirect_stdio();

		try
		{
			CL_SetupCore setup_core;
			CL_SetupDisplay setup_display;
			CL_SetupGL setup_gl;
			CL_SetupGUI setup_gui;

			examples_dir = discover_examples_dir(argc, argv);
			scan_examples();

			if (examples.empty())
			{
				std::cout << "No examples found in " << examples_dir << std::endl;
				console.display_close_message();
				return 1;
			}

			if (argc >= 2 && argv[1][0] != '-')
			{
				int idx = find_example(argv[1]);
				if (idx < 0)
				{
					std::cout << "Unknown example: " << argv[1] << std::endl;
					list_to_stdout();
					return 1;
				}
				run_example(idx);
				return 0;
			}
			if (argc >= 2 && (std::string(argv[1]) == "--list" || std::string(argv[1]) == "-l"))
			{
				list_to_stdout();
				return 0;
			}

			const int win_w = 960;
			const int win_h = 740;
			CL_DisplayWindow display("ClanLib Examples", win_w, win_h, false, true);
			slots.connect(display.sig_window_close(), this, &ExamplesLauncher::on_quit);

			CL_ResourceManager gui_resources = load_gui_resources();
			CL_StyleManager_Silver style(&gui_resources);
			CL_GUIManager gui(&style);
			guimanager = &gui;

			slots.connect(gui.sig_paint(), this, &ExamplesLauncher::on_paint);
			slots.connect(display.get_ic()->get_keyboard().sig_key_down(),
				this, &ExamplesLauncher::on_key);
			slots.connect(display.get_ic()->get_mouse().sig_key_down(),
				this, &ExamplesLauncher::on_mouse_down);

			new CL_Label(CL_Point(24, 14),
				"ClanLib 1.0 Examples — press a big button to launch", &gui);
			new CL_Label(CL_Point(24, 38),
				"Mouse wheel or Up/Down scrolls   |   Esc quits", &gui);

			CL_Button *quit_btn = new CL_Button(
				CL_Rect(win_w - 150, 12, win_w - 24, 56), "Quit", &gui);
			slots.connect(quit_btn->sig_clicked(), this, &ExamplesLauncher::on_quit);

			grid_top = 72;
			grid_left = 24;
			grid_cols = 4;
			btn_w = 200;
			btn_h = 40;
			btn_gap_x = 14;
			btn_gap_y = 12;
			view_h = win_h - grid_top - 24;
			scroll_y = 0;

			for (std::size_t i = 0; i < examples.size(); ++i)
			{
				CL_Button *b = new CL_Button(
					CL_Rect(0, 0, btn_w, btn_h),
					examples[i].label,
					&gui);
				example_buttons.push_back(new ExampleButton(this, static_cast<int>(i), b));
			}
			layout_buttons();

			gui.run();

			for (std::size_t i = 0; i < example_buttons.size(); ++i)
				delete example_buttons[i];
			example_buttons.clear();
		}
		catch (CL_Error &e)
		{
			std::cout << "Error: " << e.message.c_str() << std::endl;
			console.display_close_message();
			return 1;
		}

		return 0;
	}

private:
	struct Example
	{
		std::string label;
		std::string path;
	};

	std::vector<Example> examples;
	std::vector<ExampleButton *> example_buttons;
	std::string examples_dir;
	CL_GUIManager *guimanager;
	CL_SlotContainer slots;

	int grid_top, grid_left, grid_cols;
	int btn_w, btn_h, btn_gap_x, btn_gap_y;
	int view_h, scroll_y;

	static std::string dirname_of(const std::string &path)
	{
		std::string::size_type p = path.find_last_of('/');
		if (p == std::string::npos)
			return ".";
		if (p == 0)
			return "/";
		return path.substr(0, p);
	}

	std::string discover_examples_dir(int argc, char **argv)
	{
		const char *env = std::getenv("CLANLIB_EXAMPLES_BIN");
		if (env && env[0])
			return std::string(env);

		std::string self = (argc > 0 && argv[0]) ? argv[0] : "";
		if (!self.empty() && self[0] == '/')
			return dirname_of(self);

		char cwd[4096];
		if (getcwd(cwd, sizeof(cwd)))
		{
			if (!self.empty())
			{
				if (self.find('/') != std::string::npos)
					return std::string(cwd) + "/" + dirname_of(self);
				return std::string(cwd);
			}
		}
		return ".";
	}

	void scan_examples()
	{
		examples.clear();
		CL_DirectoryScanner scanner;
		if (!scanner.scan(examples_dir, "clanlib-*"))
			return;

		while (scanner.next())
		{
			if (scanner.is_directory())
				continue;
			std::string name = scanner.get_name();
			if (name == "clanlib-examples" || name == "clanlib-examples-tui")
				continue;
			if (name.find("clanlib-") != 0)
				continue;

			Example ex;
			ex.path = scanner.get_pathname();
			ex.label = name.substr(std::string("clanlib-").size());
			examples.push_back(ex);
		}

		std::sort(examples.begin(), examples.end(),
			[](const Example &a, const Example &b) { return a.label < b.label; });
	}

	int find_example(const std::string &name) const
	{
		std::string short_name = name;
		const std::string prefix = "clanlib-";
		if (short_name.compare(0, prefix.size(), prefix) == 0)
			short_name = short_name.substr(prefix.size());

		for (std::size_t i = 0; i < examples.size(); ++i)
			if (examples[i].label == short_name || examples[i].label == name)
				return static_cast<int>(i);
		return -1;
	}

	void list_to_stdout() const
	{
		std::cout << "Available examples (" << examples.size() << "):\n";
		for (std::size_t i = 0; i < examples.size(); ++i)
			std::cout << "  " << (i + 1) << ") " << examples[i].label << "\n";
	}

	CL_ResourceManager load_gui_resources()
	{
		std::string from_bin =
			examples_dir + "/../share/clanlib-examples/Resources/GUIStyleSilver/gui.xml";
		const char *candidates[] = {
			"Resources/GUIStyleSilver/gui.xml",
			"GUIStyleSilver/gui.xml",
			"../../Resources/GUIStyleSilver/gui.xml",
			0
		};

		try { return CL_ResourceManager(from_bin); }
		catch (CL_Error &) {}

		for (int i = 0; candidates[i]; ++i)
		{
			try { return CL_ResourceManager(candidates[i]); }
			catch (CL_Error &) {}
		}
		throw CL_Error("Could not load GUIStyleSilver/gui.xml");
	}

	int content_height() const
	{
		int n = static_cast<int>(examples.size());
		int rows = (n + grid_cols - 1) / grid_cols;
		if (rows < 1)
			rows = 1;
		return rows * (btn_h + btn_gap_y);
	}

	void clamp_scroll()
	{
		int max_scroll = content_height() - view_h;
		if (max_scroll < 0)
			max_scroll = 0;
		if (scroll_y < 0)
			scroll_y = 0;
		if (scroll_y > max_scroll)
			scroll_y = max_scroll;
	}

	void layout_buttons()
	{
		clamp_scroll();
		for (std::size_t i = 0; i < example_buttons.size(); ++i)
		{
			int col = static_cast<int>(i) % grid_cols;
			int row = static_cast<int>(i) / grid_cols;
			int x = grid_left + col * (btn_w + btn_gap_x);
			int y = grid_top + row * (btn_h + btn_gap_y) - scroll_y;

			bool visible = (y + btn_h > grid_top) && (y < grid_top + view_h);
			example_buttons[i]->show(visible);
			if (visible)
				example_buttons[i]->set_position(CL_Rect(x, y, x + btn_w, y + btn_h));
		}
	}

	void run_example(int index)
	{
		if (index < 0 || index >= static_cast<int>(examples.size()))
			return;

		const std::string &path = examples[index].path;
		std::cout << "Launching " << examples[index].label << " ..." << std::endl;

#ifndef WIN32
		pid_t pid = fork();
		if (pid == 0)
		{
			execl(path.c_str(), path.c_str(), (char *)0);
			_exit(127);
		}
		if (pid > 0)
		{
			int status = 0;
			waitpid(pid, &status, 0);
		}
#else
		system(("\"" + path + "\"").c_str());
#endif
	}

	void on_quit()
	{
		if (guimanager)
			guimanager->quit();
	}

	void on_key(const CL_InputEvent &key)
	{
		if (key.id == CL_KEY_ESCAPE)
			on_quit();
		else if (key.id == CL_KEY_DOWN || key.id == CL_KEY_NEXT)
		{
			scroll_y += (key.id == CL_KEY_NEXT) ? view_h : (btn_h + btn_gap_y);
			layout_buttons();
		}
		else if (key.id == CL_KEY_UP || key.id == CL_KEY_PRIOR)
		{
			scroll_y -= (key.id == CL_KEY_PRIOR) ? view_h : (btn_h + btn_gap_y);
			layout_buttons();
		}
	}

	void on_mouse_down(const CL_InputEvent &e)
	{
		if (e.id == CL_MOUSE_WHEEL_UP)
		{
			scroll_y -= (btn_h + btn_gap_y) * 2;
			layout_buttons();
		}
		else if (e.id == CL_MOUSE_WHEEL_DOWN)
		{
			scroll_y += (btn_h + btn_gap_y) * 2;
			layout_buttons();
		}
	}

	void on_paint()
	{
		CL_Display::clear(CL_Color(36, 40, 48));
		CL_Display::fill_rect(
			CL_Rect(grid_left - 10, grid_top - 8,
				grid_left + grid_cols * (btn_w + btn_gap_x) + 4,
				grid_top + view_h + 8),
			CL_Color(28, 30, 36));
	}
} app;

void ExampleButton::on_click()
{
	owner->run_example(index);
}
