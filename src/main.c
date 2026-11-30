/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.c                                             :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rpanetta <rpanetta@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/10 18:12:36 by rpanetta          #+#    #+#             */
/*   Updated: 2026/11/30 12:44:49 by rpanetta         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

int	main(int argc, char *argv[])
{
	t_config		config;
	t_simulation	simulation;
	int				result;

	if (argc != 9)
		return (print_error("Expected exactly 8 arguments"));
	if (parse_config(argv, &config) != 0)
		return (print_error("Invalid numeric argument"));
	if (config.number_of_coders == 0)
		return (print_error("The number of coders must be greater than 0"));
	if (validate_scheduler(config.scheduler) != 0)
		return (print_error("Scheduler must be fifo or edf"));
	simulation.config = config;
	if (init_simulation(&simulation) != 0)
		return (1);
	result = run_simulation(&simulation);
	destroy_simulation(&simulation);
	return (result);
}
