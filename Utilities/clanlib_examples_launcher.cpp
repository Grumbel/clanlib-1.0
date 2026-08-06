/*
**  ClanLib examples launcher — graphical menu for packaged demos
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

class ExamplesLauncher : public CL_ClanApplication
{
public:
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

			// Direct launch: clanlib-examples basic2d
			if (argc >= 2 && argv[1][0] != '-')
			{
				std::string name = argv[1];
				int idx = find_example(name);
				if (idx < 0)
				{
					std::cout << "Unknown example: " << name << std::endl;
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

			CL_DisplayWindow display("ClanLib Examples", 520, 480, false, true);
			CL_Slot slot_quit = display.sig_window_close().connect(this, &ExamplesLauncher::on_quit);

			CL_ResourceManager gui_resources = load_gui_resources();
			CL_StyleManager_Silver style(&gui_resources);
			CL_GUIManager gui(&style);
			guimanager = &gui;

			CL_Slot slot_paint = gui.sig_paint().connect(this, &ExamplesLauncher::on_paint);

			// Client area content parented to the GUI manager (fullscreen root)
			CL_Label title(CL_Point(20, 16), "ClanLib 1.0 Examples", &gui);
			CL_Label hint(CL_Point(20, 40),
				"Select an example and click Run (or double-click). Esc quits.", &gui);

			listbox = new CL_ListBox(CL_Rect(20, 70, 500, 400), &gui);
			for (std::size_t i = 0; i < examples.size(); ++i)
				listbox->insert_item(examples[i].label);
			if (!examples.empty())
				listbox->set_current_item(0);

			btn_run = new CL_Button(CL_Rect(20, 420, 140, 450), "Run", &gui);
			btn_quit = new CL_Button(CL_Rect(160, 420, 280, 450), "Quit", &gui);

			slots.connect(btn_run->sig_clicked(), this, &ExamplesLauncher::on_run);
			slots.connect(btn_quit->sig_clicked(), this, &ExamplesLauncher::on_quit);
			slots.connect(listbox->sig_activated(), this, &ExamplesLauncher::on_activated);

			slots.connect(display.get_ic()->get_keyboard().sig_key_down(),
				this, &ExamplesLauncher::on_key);

			gui.run();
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
		std::string label;   // short name shown in list
		std::string path;    // full path to wrapper/binary
	};

	std::vector<Example> examples;
	std::string examples_dir;
	CL_GUIManager *guimanager;
	CL_ListBox *listbox;
	CL_Button *btn_run;
	CL_Button *btn_quit;
	CL_SlotContainer slots;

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
		// Packaged installs set this to the directory of example wrappers.
		const char *env = std::getenv("CLANLIB_EXAMPLES_BIN");
		if (env && env[0])
			return std::string(env);

		// Prefer directory of this executable (often $out/bin via wrapper)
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
			if (name == "clanlib-examples")
				continue;
			// Only runnable wrappers / binaries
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
		{
			if (examples[i].label == short_name || examples[i].label == name)
				return static_cast<int>(i);
			if (examples[i].path.size() >= name.size() &&
			    examples[i].path.compare(examples[i].path.size() - name.size(), name.size(), name) == 0)
				return static_cast<int>(i);
		}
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
		// Try locations used by the packaged layout and source tree
		const char *candidates[] = {
			"GUIStyleSilver/gui.xml",
			"../share/clanlib-examples/Resources/GUIStyleSilver/gui.xml",
			"../../Resources/GUIStyleSilver/gui.xml",
			"Resources/GUIStyleSilver/gui.xml",
			0
		};

		// Also try relative to examples_dir (nix: .../bin -> .../share/...)
		std::string from_bin = examples_dir + "/../share/clanlib-examples/Resources/GUIStyleSilver/gui.xml";

		try
		{
			return CL_ResourceManager(from_bin);
		}
		catch (CL_Error &)
		{
		}

		for (int i = 0; candidates[i]; ++i)
		{
			try
			{
				return CL_ResourceManager(candidates[i]);
			}
			catch (CL_Error &)
			{
			}
		}
		throw CL_Error("Could not load GUIStyleSilver/gui.xml");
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

	void on_run()
	{
		int idx = listbox->get_current_item();
		run_example(idx);
	}

	void on_activated(int index)
	{
		run_example(index);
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
		else if (key.id == CL_KEY_ENTER || key.id == CL_KEY_RETURN)
			on_run();
	}

	void on_paint()
	{
		CL_Display::clear(CL_Color(40, 44, 52));
	}
} app;
